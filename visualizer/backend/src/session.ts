import { createWriteStream, existsSync } from 'node:fs';
import { mkdir } from 'node:fs/promises';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { randomUUID } from 'node:crypto';
import { spawn } from 'node:child_process';
import { EventEmitter } from 'node:events';
import type { ServerResponse } from 'node:http';
import { LineBuffer } from './lineBuffer.ts';
import { parseTelemetryLine } from './protocol.ts';
import { simulatorArguments } from './request.ts';
import type {
  PacketDecisionEvent,
  SessionStatus,
  SessionView,
  SimulationRequest,
  TelemetryEvent,
} from './types.ts';

const moduleDirectory = dirname(fileURLToPath(import.meta.url));
const repositoryRoot = process.env.AHCI_REPO_ROOT
  ? resolve(process.env.AHCI_REPO_ROOT)
  : resolve(moduleDirectory, '../../..');
const sessionRoot = resolve(process.env.AHCI_SESSION_DIR ?? resolve(moduleDirectory, '../.data'));

export const simulatorPath = resolve(
  process.env.AHCI_SIM_PATH ?? resolve(repositoryRoot, 'build/ahci_sim'),
);

interface StatusNotice {
  status: SessionStatus;
  error: string | null;
}

const FORWARD_BUCKET_SECONDS = 0.01;
const MAX_FORWARD_EVENTS_PER_BUCKET = 4;

export class SimulationSession extends EventEmitter {
  readonly id = randomUUID();
  readonly startedAt = new Date();
  readonly directory = resolve(sessionRoot, this.id);
  readonly rawEventPath = resolve(this.directory, 'events.jsonl');
  status: SessionStatus = 'starting';
  completedAt: Date | null = null;
  error: string | null = null;
  eventCount = 0;
  readonly retainedEvents: TelemetryEvent[] = [];
  private readonly forwardBuckets = new Map<string, number>();

  readonly request: SimulationRequest;

  constructor(request: SimulationRequest) {
    super();
    this.request = request;
  }

  view(): SessionView {
    return {
      id: this.id,
      status: this.status,
      request: this.request,
      event_count: this.eventCount,
      retained_event_count: this.retainedEvents.length,
      started_at: this.startedAt.toISOString(),
      completed_at: this.completedAt?.toISOString() ?? null,
      error: this.error,
    };
  }

  async start(): Promise<void> {
    await mkdir(this.directory, { recursive: true });
    if (!existsSync(simulatorPath)) {
      this.fail(`C++ simulator not found at ${simulatorPath}`);
      return;
    }

    this.status = 'running';
    this.emitStatus();
    const outputDirectory = resolve(this.directory, 'csv');
    const child = spawn(simulatorPath, simulatorArguments(this.request, outputDirectory), {
      cwd: repositoryRoot,
      stdio: ['ignore', 'pipe', 'pipe'],
      shell: false,
      env: { ...process.env, LC_ALL: 'C' },
    });
    const rawOutput = createWriteStream(this.rawEventPath, { encoding: 'utf8' });
    const buffer = new LineBuffer();
    let standardError = '';

    const consume = (line: string): void => {
      rawOutput.write(`${line}\n`);
      try {
        const event = parseTelemetryLine(line);
        this.eventCount += 1;
        if (this.shouldRetain(event)) {
          this.retainedEvents.push(event);
          this.emit('telemetry', event);
        }
      } catch (error) {
        child.kill('SIGTERM');
        this.fail(error instanceof Error ? error.message : String(error));
      }
    };

    child.stdout.setEncoding('utf8');
    child.stdout.on('data', (chunk: string) => {
      for (const line of buffer.push(chunk)) consume(line);
    });
    child.stderr.setEncoding('utf8');
    child.stderr.on('data', (chunk: string) => {
      standardError = `${standardError}${chunk}`.slice(-16_000);
    });
    child.on('error', (error) => this.fail(`unable to start simulator: ${error.message}`));
    child.on('close', (code, signal) => {
      for (const line of buffer.finish()) consume(line);
      rawOutput.end(() => {
        if (this.status === 'failed') return;
        if (code !== 0) {
          this.fail(`simulator exited with code ${String(code)}${signal ? ` (${signal})` : ''}: ${standardError.trim()}`);
          return;
        }
        this.status = 'complete';
        this.completedAt = new Date();
        this.emitStatus();
      });
    });
  }

  attachSse(response: ServerResponse): () => void {
    const sendTelemetry = (event: TelemetryEvent): void => {
      response.write(`event: telemetry\ndata: ${JSON.stringify(event)}\n\n`);
    };
    const sendStatus = (notice: StatusNotice): void => {
      response.write(`event: bridge_status\ndata: ${JSON.stringify(notice)}\n\n`);
    };
    for (const event of this.retainedEvents) sendTelemetry(event);
    sendStatus({ status: this.status, error: this.error });
    this.on('telemetry', sendTelemetry);
    this.on('status', sendStatus);
    return () => {
      this.off('telemetry', sendTelemetry);
      this.off('status', sendStatus);
    };
  }

  private shouldRetain(event: TelemetryEvent): boolean {
    if (event.event_type !== 'packet_decision') return true;
    if (event.action !== 'FORWARD' || event.decision_point !== 'arrival') return true;
    const packet = event as PacketDecisionEvent;
    const bucket = Math.floor(packet.simulation_time / FORWARD_BUCKET_SECONDS);
    const key = `${packet.algorithm}:${bucket}`;
    const count = this.forwardBuckets.get(key) ?? 0;
    if (count >= MAX_FORWARD_EVENTS_PER_BUCKET) return false;
    this.forwardBuckets.set(key, count + 1);
    return true;
  }

  private fail(message: string): void {
    if (this.status === 'failed') return;
    this.status = 'failed';
    this.error = message;
    this.completedAt = new Date();
    this.emitStatus();
  }

  private emitStatus(): void {
    this.emit('status', { status: this.status, error: this.error } satisfies StatusNotice);
  }
}

export class SessionRegistry {
  private readonly sessions = new Map<string, SimulationSession>();

  create(request: SimulationRequest): SimulationSession {
    const session = new SimulationSession(request);
    this.sessions.set(session.id, session);
    void session.start();
    return session;
  }

  get(id: string): SimulationSession | undefined {
    return this.sessions.get(id);
  }
}

export const sessions = new SessionRegistry();
