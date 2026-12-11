import { ALGORITHMS, SCENARIOS, type Algorithm, type Scenario, type SimulationRequest } from './types.ts';

function object(value: unknown): Record<string, unknown> {
  if (typeof value !== 'object' || value === null || Array.isArray(value)) {
    throw new Error('simulation configuration must be a JSON object');
  }
  return value as Record<string, unknown>;
}

function finite(record: Record<string, unknown>, key: string, minimum: number, maximum: number): number {
  const value = record[key];
  if (typeof value !== 'number' || !Number.isFinite(value) || value < minimum || value > maximum) {
    throw new Error(`${key} must be a finite number from ${minimum} through ${maximum}`);
  }
  return value;
}

function integer(record: Record<string, unknown>, key: string, minimum: number, maximum: number): number {
  const value = finite(record, key, minimum, maximum);
  if (!Number.isSafeInteger(value)) throw new Error(`${key} must be a safe integer`);
  return value;
}

export function parseSimulationRequest(value: unknown): SimulationRequest {
  const record = object(value);
  if (!SCENARIOS.includes(record.scenario as Scenario)) throw new Error('scenario is invalid');
  if (!Array.isArray(record.algorithms) || record.algorithms.length < 1 ||
      !record.algorithms.every((algorithm) => ALGORITHMS.includes(algorithm as Algorithm))) {
    throw new Error('algorithms must contain one or more supported algorithms');
  }
  if (typeof record.ecn_enabled !== 'boolean') throw new Error('ecn_enabled must be boolean');
  const request: SimulationRequest = {
    scenario: record.scenario as Scenario,
    algorithms: [...new Set(record.algorithms as Algorithm[])],
    duration: finite(record, 'duration', 0.05, 120),
    queue_capacity_bytes: integer(record, 'queue_capacity_bytes', 1200, 1_000_000_000),
    bandwidth_mbps: finite(record, 'bandwidth_mbps', 0.01, 100_000),
    propagation_ms: finite(record, 'propagation_ms', 0, 10_000),
    traffic_intensity: finite(record, 'traffic_intensity', 0, 10),
    packet_size_bytes: integer(record, 'packet_size_bytes', 64, 65_535),
    burst_multiplier: finite(record, 'burst_multiplier', 0, 100),
    burst_start: finite(record, 'burst_start', 0, 120),
    burst_duration: finite(record, 'burst_duration', 0, 120),
    target_delay_ms: finite(record, 'target_delay_ms', 0.001, 10_000),
    severe_delay_ms: finite(record, 'severe_delay_ms', 0.001, 10_000),
    control_interval_ms: finite(record, 'control_interval_ms', 0.1, 1_000),
    ecn_enabled: record.ecn_enabled,
    seed: integer(record, 'seed', 0, Number.MAX_SAFE_INTEGER),
  };
  if (request.severe_delay_ms <= request.target_delay_ms) {
    throw new Error('severe_delay_ms must be greater than target_delay_ms');
  }
  if (request.burst_start > request.duration) {
    throw new Error('burst_start must not exceed duration');
  }
  return request;
}

export function simulatorArguments(request: SimulationRequest, outputDirectory: string): string[] {
  const args = [
    '--seed', String(request.seed), '--duration', String(request.duration),
    '--queue-bytes', String(request.queue_capacity_bytes),
    '--bandwidth-mbps', String(request.bandwidth_mbps),
    '--propagation-ms', String(request.propagation_ms),
    '--intensity', String(request.traffic_intensity),
    '--packet-size', String(request.packet_size_bytes),
    '--scenario', request.scenario, '--algorithm', request.algorithms.join(','),
    '--output', outputDirectory, '--burst-multiplier', String(request.burst_multiplier),
    '--burst-start', String(request.burst_start), '--burst-duration', String(request.burst_duration),
    '--control-ms', String(request.control_interval_ms), '--target-ms', String(request.target_delay_ms),
    '--severe-ms', String(request.severe_delay_ms), '--stream-json',
  ];
  if (request.ecn_enabled) args.push('--ecn');
  return args;
}
