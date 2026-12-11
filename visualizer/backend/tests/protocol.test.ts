import assert from 'node:assert/strict';
import test from 'node:test';
import { LineBuffer } from '../src/lineBuffer.ts';
import { parseTelemetryLine } from '../src/protocol.ts';
import { simulatorArguments } from '../src/request.ts';
import type { SimulationRequest } from '../src/types.ts';

test('line buffer preserves split JSONL records', () => {
  const buffer = new LineBuffer();
  assert.deepEqual(buffer.push('{"a":1}\n{"b"'), ['{"a":1}']);
  assert.deepEqual(buffer.push(':2}\n'), ['{"b":2}']);
  assert.deepEqual(buffer.finish(), []);
});

test('protocol parser accepts a simulator envelope and rejects invalid versions', () => {
  const valid = JSON.stringify({
    event_type: 'simulation_start', schema_version: 1, simulation_time: 0,
    scenario: 'steady', algorithm: 'AHCI-R', seed: 42, duration: 1,
    offered_packet_count: 10, packet_size_bytes: 1200, queue_capacity_bytes: 256000,
    link_bandwidth_bytes_per_second: 12500000, one_way_propagation_delay: 0.02,
    control_interval: 0.005,
  });
  assert.equal(parseTelemetryLine(valid).algorithm, 'AHCI-R');
  assert.throws(() => parseTelemetryLine(valid.replace('"schema_version":1', '"schema_version":2')));
  assert.throws(() => parseTelemetryLine('not-json'));
});

test('simulator arguments preserve requested deterministic parameters', () => {
  const request: SimulationRequest = {
    scenario: 'burst', algorithms: ['AHCI-R', 'RED'], duration: 5,
    queue_capacity_bytes: 256000, bandwidth_mbps: 100, propagation_ms: 20,
    traffic_intensity: 0.75, packet_size_bytes: 1200, burst_multiplier: 2,
    burst_start: 2, burst_duration: 1, target_delay_ms: 15,
    severe_delay_ms: 30, control_interval_ms: 5, ecn_enabled: true, seed: 42,
  };
  const args = simulatorArguments(request, '/tmp/output');
  assert.deepEqual(args.slice(args.indexOf('--algorithm'), args.indexOf('--algorithm') + 2),
                   ['--algorithm', 'AHCI-R,RED']);
  assert.ok(args.includes('--stream-json'));
  assert.ok(args.includes('--ecn'));
  assert.equal(args[args.indexOf('--seed') + 1], '42');
});
