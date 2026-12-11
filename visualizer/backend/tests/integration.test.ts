import assert from 'node:assert/strict';
import { existsSync } from 'node:fs';
import { readFile } from 'node:fs/promises';
import test from 'node:test';
import { SimulationSession, simulatorPath } from '../src/session.ts';
import type { SimulationRequest } from '../src/types.ts';

const request: SimulationRequest = {
  scenario: 'burst', algorithms: ['AHCI-R', 'RED', 'CoDel', 'PIE'], duration: 0.05,
  queue_capacity_bytes: 48_000, bandwidth_mbps: 10, propagation_ms: 10,
  traffic_intensity: 0.4, packet_size_bytes: 1000, burst_multiplier: 2,
  burst_start: 0.02, burst_duration: 0.01, target_delay_ms: 15,
  severe_delay_ms: 30, control_interval_ms: 5, ecn_enabled: false, seed: 4242,
};

async function complete(session: SimulationSession): Promise<void> {
  const finished = new Promise<void>((resolve, reject) => {
    session.on('status', ({ status, error }: { status: string; error: string | null }) => {
      if (status === 'complete') resolve();
      if (status === 'failed') reject(new Error(error ?? 'session failed'));
    });
  });
  await session.start();
  await finished;
}

test('bridge retains deterministic C++ telemetry and only samples forwarded visuals', {
  skip: !existsSync(simulatorPath),
}, async () => {
  const first = new SimulationSession(request);
  const second = new SimulationSession(request);
  await complete(first);
  await complete(second);
  const firstRaw = await readFile(first.rawEventPath, 'utf8');
  const secondRaw = await readFile(second.rawEventPath, 'utf8');
  assert.equal(firstRaw, secondRaw);
  const parsed = firstRaw.trim().split('\n').map((line) => JSON.parse(line) as { event_type: string });
  assert.equal(parsed.length, first.eventCount);
  assert.ok(first.retainedEvents.length <= first.eventCount);
  assert.equal(first.retainedEvents[0]?.event_type, 'simulation_start');
  assert.equal(first.retainedEvents.at(-1)?.event_type, 'simulation_end');
  const rawExceptional = firstRaw.split('\n').filter((line) =>
    line.includes('"event_type":"packet_decision"') && !line.includes('"action":"FORWARD"')).length;
  const retainedExceptional = first.retainedEvents.filter((event) =>
    event.event_type === 'packet_decision' && event.action !== 'FORWARD').length;
  assert.equal(retainedExceptional, rawExceptional);
});
