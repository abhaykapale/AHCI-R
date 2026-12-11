import { ALGORITHMS, SCENARIOS, type TelemetryEvent } from './types.ts';

const eventTypes = new Set([
  'simulation_start',
  'interval_update',
  'packet_decision',
  'simulation_end',
]);
const algorithms = new Set<string>(ALGORITHMS);
const scenarios = new Set<string>(SCENARIOS);

function requireNumber(record: Record<string, unknown>, key: string, nullable = false): void {
  const value = record[key];
  if (nullable && value === null) return;
  if (typeof value !== 'number' || !Number.isFinite(value)) {
    throw new Error(`simulator event has invalid numeric field: ${key}`);
  }
}

function requireString(record: Record<string, unknown>, key: string, nullable = false): void {
  const value = record[key];
  if (nullable && value === null) return;
  if (typeof value !== 'string') throw new Error(`simulator event has invalid string field: ${key}`);
}

function requireBoolean(record: Record<string, unknown>, key: string, nullable = false): void {
  const value = record[key];
  if (nullable && value === null) return;
  if (typeof value !== 'boolean') throw new Error(`simulator event has invalid boolean field: ${key}`);
}

export function parseTelemetryLine(line: string): TelemetryEvent {
  let value: unknown;
  try {
    value = JSON.parse(line);
  } catch (error) {
    throw new Error(`simulator emitted invalid JSON: ${String(error)}`);
  }
  if (typeof value !== 'object' || value === null || Array.isArray(value)) {
    throw new Error('simulator event must be a JSON object');
  }
  const record = value as Record<string, unknown>;
  if (!eventTypes.has(String(record.event_type))) {
    throw new Error(`unknown simulator event_type: ${String(record.event_type)}`);
  }
  if (record.schema_version !== 1) {
    throw new Error(`unsupported simulator schema_version: ${String(record.schema_version)}`);
  }
  if (typeof record.simulation_time !== 'number' || !Number.isFinite(record.simulation_time)) {
    throw new Error('simulator event has invalid simulation_time');
  }
  if (!algorithms.has(String(record.algorithm))) {
    throw new Error(`unknown simulator algorithm: ${String(record.algorithm)}`);
  }
  if (!scenarios.has(String(record.scenario))) {
    throw new Error(`unknown simulator scenario: ${String(record.scenario)}`);
  }
  if (record.event_type === 'simulation_start') {
    for (const key of ['seed', 'duration', 'offered_packet_count', 'packet_size_bytes',
      'queue_capacity_bytes', 'link_bandwidth_bytes_per_second',
      'one_way_propagation_delay', 'control_interval']) requireNumber(record, key);
  } else if (record.event_type === 'packet_decision') {
    for (const key of ['packet_id', 'probability', 'queue_bytes_before',
      'packet_size_bytes', 'packet_created_at']) requireNumber(record, key);
    requireNumber(record, 'random_draw', true);
    for (const key of ['action', 'decision_point']) requireString(record, key);
  } else if (record.event_type === 'simulation_end') {
    for (const key of ['offered_packets', 'transmitted_packets', 'throughput_mbps',
      'packet_loss_rate', 'average_rtt_ms', 'p95_rtt_ms', 'average_queue_occupancy',
      'maximum_queue_occupancy', 'link_utilization', 'aqm_drops', 'overflow_drops',
      'ecn_marks']) requireNumber(record, key);
  } else {
    for (const key of ['time', 'interval_start', 'interval_end', 'arrived_packets',
      'arrived_bytes', 'departed_packets', 'served_bytes', 'mean_queue_bytes',
      'peak_queue_bytes', 'queue_bytes', 'queue_packets', 'queue_fraction',
      'aqm_drops', 'overflow_drops', 'ecn_marks']) requireNumber(record, key);
    for (const key of ['raw_arrival_rate', 'raw_service_rate', 'filtered_arrival_rate',
      'filtered_service_rate', 'filtered_sojourn', 'delay_error', 'delay_risk',
      'rate_deficit', 'rate_risk', 'confidence_target', 'confidence',
      'remaining_buffer_bytes', 'time_to_fill', 'headroom_urgency', 'feedforward',
      'ahci_score', 'controller_probability', 'effective_probability',
      'red_average_queue_bytes', 'red_min_threshold_bytes', 'red_max_threshold_bytes',
      'red_max_probability', 'red_probability', 'codel_sojourn', 'codel_target',
      'codel_interval', 'codel_first_above_time', 'codel_next_drop_time',
      'codel_drop_count', 'codel_probability', 'pie_queue_delay', 'pie_previous_delay',
      'pie_probability', 'pie_target_delay']) requireNumber(record, key, true);
    for (const key of ['state', 'pie_state']) requireString(record, key, true);
    for (const key of ['hard_safety', 'work_conserving_guard', 'codel_dropping',
      'pie_updated']) requireBoolean(record, key, true);
  }
  return value as TelemetryEvent;
}
