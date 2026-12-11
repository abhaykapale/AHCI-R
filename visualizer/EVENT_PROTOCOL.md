# AHCI-R Simulator Event Protocol

This document defines the visualization interface emitted by the C++ simulator. The simulator remains the source of truth: the stream observes values after the existing algorithm and metric calculations and does not recalculate congestion state, probability, queue occupancy, or packet outcomes.

## Enabling the stream

Write JSON Lines to standard output:

```bash
./build/ahci_sim --scenario burst --algorithm all --stream-json \
  --output output
```

When `--stream-json` is used, standard output contains only JSON objects so it can be piped directly to a visualizer. Errors still use standard error. CSV files are written normally.

Write the same stream to a file while keeping the existing human-readable console summary:

```bash
./build/ahci_sim --scenario burst --algorithm all \
  --stream-json-file output/events.jsonl --output output
```

The format is UTF-8 JSON Lines: each line is one complete JSON object. Consumers must process lines incrementally and must not expect one enclosing JSON array.

## Common envelope

Every event has these fields.

| Field | Type | Meaning |
|---|---:|---|
| `event_type` | string | `simulation_start`, `interval_update`, `packet_decision`, or `simulation_end` |
| `schema_version` | integer | Protocol version; currently `1` |
| `simulation_time` | number | Event time in simulated seconds |
| `scenario` | string | Scenario name used by the simulator |
| `algorithm` | string | `AHCI-R`, `RED`, `CoDel`, or `PIE` |

All finite numeric values are JSON numbers. A value that does not exist, is not meaningful for the selected algorithm, or is mathematically infinite is encoded as JSON `null`. In particular, an infinite AHCI-R time-to-fill is `null`, not a string such as `"inf"`.

## Event ordering

The file contains one contiguous block per scenario/algorithm pair:

1. exactly one `simulation_start`;
2. zero or more `packet_decision` and `interval_update` events in nondecreasing simulation-time order;
3. exactly one `simulation_end`.

Scenario blocks follow the CLI scenario order. Algorithm blocks follow the CLI algorithm order. At equal timestamps, the simulator retains its established processing order: service completion, control update, then packet arrival. Instrumentation does not make random draws and therefore cannot change algorithm decisions.

## `simulation_start`

| Field | Type | Unit/meaning |
|---|---:|---|
| `seed` | integer | Base deterministic seed |
| `duration` | number | seconds |
| `offered_packet_count` | integer | Number of generated packets replayed to this algorithm |
| `packet_size_bytes` | integer | bytes |
| `queue_capacity_bytes` | integer | bytes |
| `link_bandwidth_bytes_per_second` | number | bytes/s |
| `one_way_propagation_delay` | number | seconds |
| `control_interval` | number | seconds |

The offered count must be identical for all algorithms in the same scenario.

Example:

```json
{"event_type":"simulation_start","schema_version":1,"simulation_time":0,"scenario":"burst","algorithm":"AHCI-R","seed":42,"duration":10,"offered_packet_count":10963,"packet_size_bytes":1200,"queue_capacity_bytes":256000,"link_bandwidth_bytes_per_second":12500000,"one_way_propagation_delay":0.02,"control_interval":0.005}
```

## `packet_decision`

One arrival decision is emitted for every offered packet. CoDel can additionally emit a dequeue decision for a packet because its control point is dequeue time.

| Field | Type | Unit/meaning |
|---|---:|---|
| `packet_id` | integer | Packet identity assigned by `TrafficGenerator` |
| `simulation_time` | number | Decision time, seconds |
| `action` | string | `FORWARD`, `MARK_ECN`, `DROP_AQM`, or `DROP_OVERFLOW` |
| `probability` | number | Probability supplied to the decision engine; overflow uses `1` |
| `random_draw` | number or null | Seeded uniform draw; `null` when no draw was needed |
| `queue_bytes_before` | integer | Queue bytes immediately before the decision |
| `decision_point` | string | `arrival` or `dequeue` |
| `packet_size_bytes` | integer | Offered packet size in bytes |
| `packet_created_at` | number | Original offered-packet creation time, seconds |

The tuple `(packet_id, packet_size_bytes, packet_created_at)` from arrival decisions is the canonical offered sequence. It is identical across algorithms. The action and decision random draw are allowed to differ.

Example:

```json
{"event_type":"packet_decision","schema_version":1,"simulation_time":0.0132,"scenario":"burst","algorithm":"RED","packet_id":91,"action":"FORWARD","probability":0.012,"random_draw":0.64,"queue_bytes_before":36000,"decision_point":"arrival","packet_size_bytes":1200,"packet_created_at":0.0132}
```

## `interval_update`

### Common measured fields

| Field | Type | Unit/meaning |
|---|---:|---|
| `time` | number | Same control timestamp as `simulation_time`, seconds |
| `interval_start`, `interval_end` | number | Measurement window bounds, seconds |
| `arrived_packets`, `departed_packets` | integer | Packets counted in the interval |
| `arrived_bytes`, `served_bytes` | integer | bytes counted in the interval |
| `mean_queue_bytes` | number | Time-weighted mean queue occupancy, bytes |
| `peak_queue_bytes` | integer | Maximum queue occupancy in the interval, bytes |
| `queue_bytes` | integer | End-of-interval queue occupancy, bytes |
| `queue_packets` | integer | End-of-interval queued packet count |
| `queue_fraction` | number | `queue_bytes / queue_capacity_bytes` |
| `aqm_drops` | integer | Deliberate AQM drops during this interval |
| `overflow_drops` | integer | Finite-buffer overflow drops during this interval |
| `ecn_marks` | integer | ECN marks during this interval |

Drop and mark counts are interval-local, not cumulative.

### AHCI-R fields

These fields are actual values from `AHCIEngine::update`.

| Field | Type | Unit/meaning |
|---|---:|---|
| `raw_arrival_rate` | number | bytes/s |
| `raw_service_rate` | number | bytes/s |
| `filtered_arrival_rate` | number | bytes/s |
| `filtered_service_rate` | number | bytes/s |
| `filtered_sojourn` | number | seconds |
| `delay_error` | number | Signed normalized controller error |
| `delay_risk` | number | Bounded delay risk `[0,1]` |
| `rate_deficit` | number | Filtered arrival minus service rate, bytes/s; may be negative |
| `rate_risk` | number | Bounded positive-deficit risk `[0,1]` |
| `confidence_target` | number | Raw reliability target `[0,1]` |
| `confidence` | number | Smoothed and slew-limited feed-forward authority `[0,1]` |
| `remaining_buffer_bytes` | number | Capacity minus interval peak, clipped at zero |
| `time_to_fill` | number or null | seconds; `null` means no positive excess rate |
| `headroom_urgency` | number | Bounded time-to-fill gate `[0,1]` |
| `feedforward` | number | Confidence × rate risk × urgency |
| `ahci_score` | number | Bounded telemetry index `[0,1]` |
| `controller_probability` | number | Internal bounded controller probability |
| `effective_probability` | number | Probability after the work-conserving guard |
| `state` | string | `NORMAL`, `WARNING`, `CONGESTED`, or `SEVERE` |
| `hard_safety` | boolean | Hard queue/overflow safety latch state |
| `work_conserving_guard` | boolean | Small-queue probability suppression state |

For RED, CoDel, and PIE, AHCI-specific fields are `null`. They are never filled with zeros merely to satisfy a rectangular schema.

### RED fields

| Field | Type | Unit/meaning |
|---|---:|---|
| `red_average_queue_bytes` | number | RED queue EWMA, bytes |
| `red_min_threshold_bytes` | number | Minimum threshold, bytes |
| `red_max_threshold_bytes` | number | Maximum threshold, bytes |
| `red_max_probability` | number | Configured probability at the upper linear threshold |
| `red_probability` | number | Most recently calculated RED decision probability |

RED has no congestion state machine, so the common `state` field is `null`.

### CoDel fields

| Field | Type | Unit/meaning |
|---|---:|---|
| `codel_sojourn` | number | Most recent dequeue sojourn, seconds |
| `codel_dropping` | boolean | Current dropping state |
| `codel_target` | number | Target sojourn, seconds |
| `codel_interval` | number | Persistence/control interval, seconds |
| `codel_first_above_time` | number | Scheduled persistence deadline, seconds; zero if inactive |
| `codel_next_drop_time` | number | Next scheduled drop time, seconds; zero if not scheduled |
| `codel_drop_count` | integer | Count used by the inverse-square-root schedule |
| `codel_probability` | null | CoDel uses a deterministic drop schedule rather than a continuous probability; exact per-packet probability is in `packet_decision` |
| `state` | string | `CONGESTED` while dropping, otherwise `NORMAL` |

Actual packet actions remain in `packet_decision`; the interval event is a state snapshot.

### PIE fields

| Field | Type | Unit/meaning |
|---|---:|---|
| `pie_queue_delay` | number | Queue-derived delay, seconds |
| `pie_previous_delay` | number | Delay retained before this interval's possible update, seconds |
| `pie_probability` | number | Current PIE probability |
| `pie_target_delay` | number | Target delay, seconds |
| `pie_updated` | boolean | Whether the PIE probability controller ran at this tick |
| `pie_state` | string | `NORMAL`, `CONGESTED`, or `SEVERE` |
| `state` | string | Same current PIE state for generic visualizers |

### Baseline nullability example

This shortened RED event demonstrates the intended distinction between unavailable AHCI telemetry and real zero-valued RED telemetry:

```json
{"event_type":"interval_update","schema_version":1,"simulation_time":0.005,"scenario":"steady","algorithm":"RED","ahci_score":null,"confidence":null,"state":null,"queue_bytes":0,"queue_packets":0,"queue_fraction":0,"aqm_drops":0,"overflow_drops":0,"ecn_marks":0,"red_average_queue_bytes":0,"red_probability":0,"codel_sojourn":null,"pie_queue_delay":null}
```

## `simulation_end`

| Field | Type | Unit/meaning |
|---|---:|---|
| `offered_packets`, `transmitted_packets` | integer | Whole-run packet counts |
| `throughput_mbps` | number | Mbit/s |
| `packet_loss_rate` | number | `(AQM drops + overflow drops) / offered packets` |
| `average_rtt_ms`, `p95_rtt_ms` | number | Synthetic evaluation RTT, milliseconds |
| `average_queue_occupancy` | number | Time-weighted fraction of buffer capacity |
| `maximum_queue_occupancy` | number | Maximum fraction of buffer capacity |
| `link_utilization` | number | Busy-time fraction |
| `aqm_drops`, `overflow_drops`, `ecn_marks` | integer | Whole-run counts |

## Consumer rules

1. Select fields by name; field order is deterministic but is not semantic.
2. Treat unknown fields as forward-compatible additions.
3. Check `schema_version` before relying on required fields.
4. Preserve 64-bit packet IDs as integers.
5. Use arrival decisions—not CoDel dequeue decisions—when comparing the offered packet sequence.
6. Do not replace `null` baseline fields with zero during scientific analysis; `null` means not applicable or unavailable.
7. Use `simulation_time` for event ordering and `interval_start`/`interval_end` for window-based plots.

## Determinism guarantee

For a fixed executable, C++ standard-library implementation, configuration, and seed, the JSON Lines bytes are deterministic. The stream does not consume random numbers. `TrafficGenerator` creates the packet vector once per scenario, and `Simulator` replays that same vector to every algorithm. Only the AQM decision stream and resulting queue evolution may differ.
