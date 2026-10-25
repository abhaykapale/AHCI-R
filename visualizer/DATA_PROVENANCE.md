# Visualization Data Provenance

This table is the implementation audit for the rule that the browser is not a second simulator.

| Displayed value | Source | Browser operation |
|---|---|---|
| Scenario, seed, duration, queue capacity, link capacity | `simulation_start` and the submitted configuration | Direct display |
| Packet ID, action, probability, random draw, queue-before | `packet_decision` | Direct display |
| Packet position | Real `packet_decision.simulation_time`, action, and playback time | Linear visual interpolation only; no numerical telemetry is produced |
| Queue bytes, packets, fraction | `interval_update.queue_*` | Direct display |
| AHCI arrival/service rates | `raw_*` and `filtered_*` fields | Direct display |
| Baseline offered/service rate | `arrived_bytes`, `served_bytes`, `interval_start`, `interval_end` | Exact bytes divided by exact interval duration |
| Interval link utilization | Derived service rate and `simulation_start.link_bandwidth_bytes_per_second` | Exact ratio, clipped to the physical `[0,1]` display range |
| AHCI queueing delay | `filtered_sojourn` | Direct display |
| CoDel delay | `codel_sojourn` | Direct display |
| PIE delay | `pie_queue_delay` | Direct display |
| RED delay | Not provided | `N/A` |
| AHCI probability | `effective_probability` | Direct display |
| RED probability | `red_probability` | Direct display |
| PIE probability | `pie_probability` | Direct display |
| CoDel continuous probability | Not meaningful for scheduled deterministic drops | `N/A`; exact scheduled actions remain packet events |
| Delay risk, rate deficit/risk, confidence, headroom, feed-forward, AHCI score | AHCI fields in `interval_update` | Direct display |
| AQM/overflow/ECN totals at the playhead | Interval-local counters | Integer sum of completed real intervals |
| Live loss fraction | Summed real AQM + overflow drops divided by summed real arrivals | Exact aggregate of interval counters |
| Final throughput, loss, RTT, utilization | `simulation_end` | Hidden until the playhead reaches the end, then displayed directly |
| Controller explanations | Deterministic predicates over current AHCI fields | Technical wording only; no new value or causal claim is generated |
| Event timeline | Actual packet actions, AHCI threshold crossings, state changes, and configured burst boundary | Deterministic extraction with original timestamps |
| Comparison charts | Per-algorithm `interval_update` fields | Reveal only samples at or before the current replay time |

## Forward-packet display policy

The backend writes every simulator line to the raw session JSONL file. To prevent tens of thousands of DOM/store objects, it retains at most the first four real forwarded arrival events per 10 ms simulation bucket per algorithm for canvas animation. It retains every non-forward decision. Sampling is deterministic and never changes packet fields or outcomes.

## Prohibited behavior

The frontend contains no `Math.random`, congestion equation, synthetic telemetry generator, fallback numerical dataset, or algorithm ranking. Missing values remain `null` in the protocol and appear as `N/A` in the interface.
