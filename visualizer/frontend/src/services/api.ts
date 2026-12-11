import type { BridgeStatus, SimulationConfig, TelemetryEvent } from '../types/telemetry';

interface SessionResponse {
  id: string;
  status: string;
}

interface StatusNotice {
  status: 'starting' | 'running' | 'complete' | 'failed';
  error: string | null;
}

export async function createSimulation(config: SimulationConfig): Promise<SessionResponse> {
  const response = await fetch('/api/simulations', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(config),
  });
  const result = await response.json() as SessionResponse & { error?: string };
  if (!response.ok) throw new Error(result.error ?? `bridge returned HTTP ${response.status}`);
  return result;
}

export function connectTelemetry(
  sessionId: string,
  onTelemetry: (events: TelemetryEvent[]) => void,
  onStatus: (status: BridgeStatus, error: string | null) => void,
): () => void {
  const source = new EventSource(`/api/simulations/${encodeURIComponent(sessionId)}/events`);
  let pending: TelemetryEvent[] = [];
  let timer: number | null = null;
  const flush = (): void => {
    if (timer !== null) window.clearTimeout(timer);
    timer = null;
    if (pending.length === 0) return;
    const batch = pending;
    pending = [];
    onTelemetry(batch);
  };
  source.addEventListener('telemetry', (message) => {
    const event = JSON.parse((message as MessageEvent<string>).data) as TelemetryEvent;
    pending.push(event);
    if (pending.length >= 250) flush();
    else if (timer === null) timer = window.setTimeout(flush, 16);
  });
  source.addEventListener('bridge_status', (message) => {
    const notice = JSON.parse((message as MessageEvent<string>).data) as StatusNotice;
    if (notice.status === 'complete') {
      flush();
      onStatus('ready', null);
      source.close();
    } else if (notice.status === 'failed') {
      flush();
      onStatus('error', notice.error);
      source.close();
    }
    else onStatus('generating', null);
  });
  source.onerror = () => {
    if (source.readyState === EventSource.CLOSED) {
      onStatus('error', 'Telemetry connection closed before completion.');
    }
  };
  return () => {
    if (timer !== null) window.clearTimeout(timer);
    source.close();
  };
}
