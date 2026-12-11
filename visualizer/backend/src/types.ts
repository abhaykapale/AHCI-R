export const ALGORITHMS = ['AHCI-R', 'RED', 'CoDel', 'PIE'] as const;
export const SCENARIOS = ['steady', 'burst', 'sustained', 'changing'] as const;

export type Algorithm = (typeof ALGORITHMS)[number];
export type Scenario = (typeof SCENARIOS)[number];
export type CongestionState = 'NORMAL' | 'WARNING' | 'CONGESTED' | 'SEVERE';
export type PacketAction = 'FORWARD' | 'MARK_ECN' | 'DROP_AQM' | 'DROP_OVERFLOW';

export interface EventEnvelope {
  event_type: 'simulation_start' | 'interval_update' | 'packet_decision' | 'simulation_end';
  schema_version: 1;
  simulation_time: number;
  scenario: Scenario;
  algorithm: Algorithm;
}

export interface SimulationStartEvent extends EventEnvelope {
  event_type: 'simulation_start';
  seed: number;
  duration: number;
  offered_packet_count: number;
  packet_size_bytes: number;
  queue_capacity_bytes: number;
  link_bandwidth_bytes_per_second: number;
  one_way_propagation_delay: number;
  control_interval: number;
}

export interface IntervalUpdateEvent extends EventEnvelope {
  event_type: 'interval_update';
  time: number;
  interval_start: number;
  interval_end: number;
  arrived_packets: number;
  arrived_bytes: number;
  departed_packets: number;
  served_bytes: number;
  mean_queue_bytes: number;
  peak_queue_bytes: number;
  raw_arrival_rate: number | null;
  raw_service_rate: number | null;
  filtered_arrival_rate: number | null;
  filtered_service_rate: number | null;
  filtered_sojourn: number | null;
  delay_error: number | null;
  delay_risk: number | null;
  rate_deficit: number | null;
  rate_risk: number | null;
  confidence_target: number | null;
  confidence: number | null;
  remaining_buffer_bytes: number | null;
  time_to_fill: number | null;
  headroom_urgency: number | null;
  feedforward: number | null;
  ahci_score: number | null;
  controller_probability: number | null;
  effective_probability: number | null;
  state: CongestionState | null;
  hard_safety: boolean | null;
  work_conserving_guard: boolean | null;
  queue_bytes: number;
  queue_packets: number;
  queue_fraction: number;
  aqm_drops: number;
  overflow_drops: number;
  ecn_marks: number;
  red_average_queue_bytes: number | null;
  red_min_threshold_bytes: number | null;
  red_max_threshold_bytes: number | null;
  red_max_probability: number | null;
  red_probability: number | null;
  codel_sojourn: number | null;
  codel_dropping: boolean | null;
  codel_target: number | null;
  codel_interval: number | null;
  codel_first_above_time: number | null;
  codel_next_drop_time: number | null;
  codel_drop_count: number | null;
  codel_probability: number | null;
  pie_queue_delay: number | null;
  pie_previous_delay: number | null;
  pie_probability: number | null;
  pie_target_delay: number | null;
  pie_updated: boolean | null;
  pie_state: CongestionState | null;
}

export interface PacketDecisionEvent extends EventEnvelope {
  event_type: 'packet_decision';
  packet_id: number;
  action: PacketAction;
  probability: number;
  random_draw: number | null;
  queue_bytes_before: number;
  decision_point: 'arrival' | 'dequeue';
  packet_size_bytes: number;
  packet_created_at: number;
}

export interface SimulationEndEvent extends EventEnvelope {
  event_type: 'simulation_end';
  offered_packets: number;
  transmitted_packets: number;
  throughput_mbps: number;
  packet_loss_rate: number;
  average_rtt_ms: number;
  p95_rtt_ms: number;
  average_queue_occupancy: number;
  maximum_queue_occupancy: number;
  link_utilization: number;
  aqm_drops: number;
  overflow_drops: number;
  ecn_marks: number;
}

export type TelemetryEvent =
  | SimulationStartEvent
  | IntervalUpdateEvent
  | PacketDecisionEvent
  | SimulationEndEvent;

export interface SimulationRequest {
  scenario: Scenario;
  algorithms: Algorithm[];
  duration: number;
  queue_capacity_bytes: number;
  bandwidth_mbps: number;
  propagation_ms: number;
  traffic_intensity: number;
  packet_size_bytes: number;
  burst_multiplier: number;
  burst_start: number;
  burst_duration: number;
  target_delay_ms: number;
  severe_delay_ms: number;
  control_interval_ms: number;
  ecn_enabled: boolean;
  seed: number;
}

export type SessionStatus = 'starting' | 'running' | 'complete' | 'failed';

export interface SessionView {
  id: string;
  status: SessionStatus;
  request: SimulationRequest;
  event_count: number;
  retained_event_count: number;
  started_at: string;
  completed_at: string | null;
  error: string | null;
}
