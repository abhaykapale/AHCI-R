# AHCI-R Specification

AHCI-R controls a finite output queue using local sojourn-delay feedback and confidence-gated rate-deficit feed-forward. This specification describes the C++ implementation in [algorithms.cpp](../src/algorithms.cpp), with defaults from [types.hpp](../include/ahci/types.hpp). Rates use bytes per second and time uses seconds. `clip(x,a,b)` clamps to the closed interval; `clip01(x)=clip(x,0,1)`.

## Measurements and filtering

For a completed interval of length `dt`, offered rate is `A=arrived_bytes/dt` and service rate is `S=served_bytes/dt`. Offered traffic is counted before admission or AQM decisions. Service bytes are counted at serialization completion. Backlog time includes a packet in service; queued bytes exclude that packet.

Arrival and service filters use the same fixed coefficient `alpha_r=1-exp(-control_interval/rate_time_constant)`. Each initializes from its first sample, then applies `x_hat=alpha_r*x+(1-alpha_r)*x_hat_previous`. A shortened final interval uses its actual length for raw rates but retains this configured coefficient.

Sojourn is sampled at successful dequeue, before serialization. The first sample initializes the delay filter. Later samples use `alpha_d=1-exp(-elapsed/delay_time_constant)`. At a control tick with an empty queue, an initialized delay filter also decays toward zero using the actual interval length. A nonempty queue with no new sample retains the previous delay; an uninitialized filter reports zero.

## Predictive evidence

The positive rate deficit is `E=max(0,A_hat-S_hat)`. Normalized risk is

```text
R = clip01(E / (C_nom * rate_risk_saturation))
H = max(0, B - queue_peak_bytes)
fill_time = H/E if E > 0, otherwise infinity
T_h = control_interval
T_g = 3 * control_interval
x = clip01((T_g-fill_time)/(T_g-T_h))
G = x*x*(3-2*x)
```

Infinite fill time gives `G=0`. `C_nom` is configured nominal link capacity. The implementation does not estimate a service-capacity envelope or substitute a learned effective capacity.

Measurement confidence uses arrival/departure counts and valid/backlogged time from the interval:

```text
c_A = 1-exp(-arrival_samples/arrival_sample_target)
c_S = 1-exp(-service_samples/service_sample_target)
c_T = clip01(valid_counter_time/dt)
c_B = sqrt(clip01(backlogged_time/dt))
c_target = clip01(c_T * sqrt(c_A*c_S) * c_B)
```

On the first confidence update, `c=c_target`. Otherwise:

```text
candidate = c_previous + confidence_alpha*(c_target-c_previous)
c = clip01(c_previous + clip(candidate-c_previous, -confidence_slew, confidence_slew))
```

Invalid counters or a capacity-reconfigured flag immediately set target and confidence to zero. They do not reset the arrival/service filters. The bundled traffic scenarios change offered load, not link capacity; the reconfiguration flag is an engine input hook.

Feed-forward evidence is `F=clip01(c*R*G)`. Delay risk and the reported congestion index are

```text
D = clip01((delay_hat-target_delay)/(severe_delay-target_delay))
AHCI = clip01(1-(1-D)*(1-feedforward_cap*F))
```

AHCI is an explanatory metric. The probability controller uses delay error and `F` directly.

## Probability and guards

The update order is significant:

1. Compute `e=clip((delay_hat-target_delay)/target_delay,-1,error_max)` and `dp=Ki*e+Kp*(e-e_previous)+Kf*F`.
2. Set `dp=0` when the existing probability is at/beyond an ordinary bound and the increment points farther outward.
3. Clamp `dp` to `[-downward_slew,upward_slew]`, then clamp `p+dp` to `[0,probability_max]`.
4. If the queue is empty and delay is below half target, multiply `p` by `1-idle_decay`; values below `1e-9` become zero.
5. Latch safety when interval peak fraction is at least `hard_queue_fraction`, or any overflow occurred. Otherwise release it when the current queue fraction is below `release_queue_fraction`. While latched, set `p=max(p,safety_probability)`.
6. Compute the small-queue guard: delay below half target, `F<feedforward_minimum`, and at most two queued packets. Effective probability is zero under this guard, otherwise `p`.
7. Update telemetry state, store the trace and save `e` as the previous error.

For each arrival, the current occupancy check independently returns at least `safety_probability` when queue fraction is at least `hard_queue_fraction`. This can override a zero guarded effective probability. Safety is applied after ordinary bounds and slew, so those bounds describe the ordinary controller rather than an unconditional safety cap.

## Packet decisions

The router first counts offered traffic and rejects packets that cannot fit as `DROP_OVERFLOW`. Otherwise it requests the algorithm decision. With positive effective probability it draws a seeded uniform variate; a selected ECN-capable packet is marked when ECN is enabled, otherwise dropped as `DROP_AQM`. At zero probability the decision engine forwards without consuming a random draw. Accepted packets receive an enqueue timestamp. Overflow, AQM drops and ECN marks are recorded separately.

## Telemetry states

States never select controller gains. `CongestionStateMachine::update` processes severe conditions first: severe delay, fill time at most one control interval, interval peak at least the hard fraction, or overflow immediately yields SEVERE. Release requires three safe updates with delay below `0.8*severe_delay`, fill time above the guard horizon and peak fraction below the release threshold.

Outside SEVERE, above-target delay increments an entry counter and its second qualifying update sets CONGESTED. CONGESTED releases to WARNING after three updates below `0.8*target_delay`. Otherwise feed-forward of at least `0.1` or delay of at least `0.8*target_delay` yields WARNING; WARNING releases to NORMAL after three safe updates. Counters and early returns follow the source ordering; no separate state-controlled probability policy exists.

## Default parameters

| Parameter | Default |
| --- | ---: |
| Control interval | 0.005 s |
| Target / severe delay | 0.015 / 0.030 s |
| Delay / rate time constant | 0.0075 / 0.005 s |
| Confidence alpha / slew | 0.25 / 0.25 |
| Arrival / service sample target | 32 / 32 |
| Rate risk saturation | 1 |
| Feed-forward cap | 0.5 |
| Integral / proportional / feed-forward gain | 0.015 / 0.12 / 0.015 |
| Error upper bound | 4 |
| Ordinary maximum probability | 0.50 |
| Upward / downward slew | 0.05 / 0.02 |
| Idle decay | 0.02 |
| Feed-forward minimum for small-queue guard | 0.05 |
| Hard / release queue fraction | 0.98 / 0.90 |
| Safety probability | 0.10 |

## Verification and scope

[Mathematical verification](Mathematical-Verification.md) checks 19 values for one interval, including confidence, headroom, score and slew-limited probability. CTest also checks queue behavior, deterministic traffic and event telemetry. Simplified RED, CoDel and PIE are implemented in [baselines.cpp](../src/baselines.cpp).

The controller uses constant work and scalar state per interval and per packet; the FIFO stores one record per queued packet. Seeded runs are repeatable within a toolchain. C++ random distributions need not produce identical samples across standard libraries. Open-loop traffic, simplified baselines and experimental gains limit comparative conclusions. Responsive TCP, capacity-envelope estimation, global stability proofs and additional baselines are outside the implemented model.
