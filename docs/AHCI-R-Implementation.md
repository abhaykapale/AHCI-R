# AHCI-R Implementation

# 1. Problem being solved

Routers receive packets from traffic sources and transmit them through an output link. When packets arrive faster than the link can transmit them, packets wait in a finite queue.


If this continues, queueing delay rises and the buffer eventually overflows. Waiting for overflow, as in a simple DropTail queue, causes high delay, bursty loss, and poor performance for interactive traffic.

Active Queue Management (AQM) tries to signal congestion before overflow by dropping a selected packet or marking an ECN-capable packet.

**Research problem:** design a router-local AQM that reacts to sudden overload early, but does not overreact to noise or harmless short bursts.

## Why one congestion signal is not enough

| Signal | Useful information | Problem if used alone |
|---|---|---|
| Queue occupancy | Remaining buffer space | Buffer-size dependent and correlated with delay |
| Queueing delay | Actual harm at this queue | Usually increases after a queue has formed |
| Arrival rate | Incoming pressure | High arrival rate is harmless if service is equally high |
| Utilization/service | Output activity | Low service may simply mean the queue is idle |
| Packet loss | Serious congestion outcome | Late and partly caused by the AQM itself |
| End-to-end RTT | Total path delay | Not reliably observable or attributable to one router |

AHCI-R uses router-local delay feedback and a gated rate-deficit predictor.

# 2. Core idea

AHCI-R gives each measurement one specific role:

- **Local sojourn delay** is the primary feedback signal. It measures congestion already affecting packets.
- **Arrival minus service rate** is feed-forward evidence. It predicts whether the queue is growing.
- **Measurement confidence** decides whether the rate prediction is trustworthy.
- **Time to fill the remaining buffer** decides whether the predicted growth is urgent.
- **Queue occupancy** is used only for headroom and last-resort safety.
- **RTT and packet loss are not control inputs.** They are evaluation outcomes.

The central idea is:

> Use local delay to measure congestion that already exists, and use a trustworthy, urgent rate deficit to predict congestion that is about to become harmful.


This is not a fixed weighted sum of five metrics. It is a structured feedback and feed-forward controller.

# 3. Mathematical model

## 3.1 Measurements and filtering

The controller updates every control interval $\Delta$. The implementation initially uses

$$
\Delta=5\ \text{ms}.
$$

The raw offered and service rates are

$$
A_k=\frac{\text{arrived bytes in interval }k}{\Delta},
\qquad
S_k=\frac{\text{served bytes in interval }k}{\Delta}.
$$

Arrivals are counted before the AQM decision. This prevents the algorithm from reducing its own measured arrival rate by dropping packets.

Noisy measurements are smoothed using an Exponentially Weighted Moving Average:

$$
\hat{x}_k=\alpha x_k+(1-\alpha)\hat{x}_{k-1},
\qquad
\alpha=1-e^{-\Delta/\tau}.
$$

Arrival and service use the same filter to avoid creating a false difference through unequal filter delay.

For a dequeued packet $j$, local sojourn delay is

$$
d_j=t_{\text{dequeue},j}-t_{\text{enqueue},j}.
$$

This is waiting time at the current router, not end-to-end RTT.

## 3.2 Delay feedback

Let $d_t$ be the target delay and $d_s$ the severe delay. Delay risk is

$$
D_k=\operatorname{clip}_{[0,1]}
\left(\frac{\hat d_k-d_t}{d_s-d_t}\right).
$$

With $d_t=15$ ms and $d_s=30$ ms:

- delay at or below 15 ms gives $D=0$;
- delay of 22.5 ms gives $D=0.5$;
- delay at or above 30 ms gives $D=1$.

The thresholds have a physical meaning. Dataset min/max normalization is avoided because its meaning changes between experiments.

## 3.3 Rate-deficit prediction

The queue conservation relationship is

$$
\frac{dQ}{dt}=A-S.
$$

Therefore the positive predicted queue-growth rate is

$$
E_k=\max(0,\hat A_k-\hat S_k).
$$

It is normalized by configured nominal link capacity:

$$
R_k=\operatorname{clip}_{[0,1]}
\left(\frac{E_k}{C_{\text{nom}}r_{\max}}\right).
$$

Arrival rate and utilization are not treated as separate votes. Their physically useful relationship is the mismatch between incoming and served traffic.

## 3.4 Is the predicted growth urgent?

Remaining buffer space is

$$
H_k=\max(0,B-Q_k^{\text{peak}}).
$$

Predicted time to fill is

$$
\tau_{\text{fill},k}=\frac{H_k}{E_k}.
$$

If $E_k=0$, fill time is infinity. Define $T_h=\Delta$ and $T_g=3\Delta$. The headroom urgency is

$$
G_k=\operatorname{smoothstep}
\left(\frac{T_g-\tau_{\text{fill},k}}{T_g-T_h}\right),
$$

where

$$
\operatorname{smoothstep}(x)=
\begin{cases}
0, & x\le0,\\
3x^2-2x^3, & 0<x<1,\\
1, & x\ge1.
\end{cases}
$$

Thus the rate predictor is inactive when the buffer can absorb the predicted growth for at least three control intervals, and fully urgent when it may fill within one interval.

## 3.5 Can the rate estimate be trusted?

Arrival and departure sample adequacy are

$$
c_A=1-e^{-N^A_k/N_A^*},
\qquad
c_S=1-e^{-N^S_k/N_S^*}.
$$

Counter coverage and backlog coverage are

$$
c_T=\operatorname{clip}_{[0,1]}
\left(\frac{t_{\text{valid}}}{\Delta}\right),
\qquad
c_B=\sqrt{\operatorname{clip}_{[0,1]}
\left(\frac{t_{\text{backlogged}}}{\Delta}\right)}.
$$

The target confidence is

$$
c_r^*=c_T\sqrt{c_Ac_S}\,c_B.
$$

Confidence is EWMA-smoothed and slew-limited. A counter failure immediately sets confidence to zero.

The final predictive evidence is

$$
F_k=c_r[k]R_kG_k.
$$

Multiplication is important: prediction influences the controller only when the measurement is reliable, positive growth exists, and that growth is urgent.

## 3.6 AHCI score and probability controller

The reported congestion index is

$$
AHCI_k=1-(1-D_k)(1-\eta F_k),
\qquad 0\le AHCI_k\le1.
$$

Equivalently,

$$
AHCI_k=D_k+\eta F_k-D_k\eta F_k.
$$

The interaction term avoids double counting. With $\eta=0.5$, prediction alone cannot push the score above 0.5.

**Important:** AHCI is an explanatory score. It is not directly used as the packet-drop probability.

The controller uses signed normalized delay error:

$$
e_k=\operatorname{clip}
\left(\frac{\hat d_k-d_t}{d_t},-1,e_{\max}\right).
$$

The probability update is

$$
\Delta p_k^*=K_Ie_k+K_P(e_k-e_{k-1})+K_FF_k,
$$

$$
p_k=\operatorname{clip}
\left(p_{k-1}+\operatorname{clip}(\Delta p_k^*,-\delta_{down},\delta_{up}),
0,p_{\max}\right).
$$

- $K_Ie_k$ responds to persistent delay error.
- $K_P(e_k-e_{k-1})$ responds to the delay trend and supplies damping.
- $K_FF_k$ provides bounded early action.

Anti-windup, probability bounds, separate upward/downward slew limits, and idle decay prevent extreme or persistent action.

# 4. Why this mathematical structure was selected

1. **Start with queue physics:** $dQ/dt=A-S$ identifies rate mismatch as the cause of queue growth.
2. **Control actual harm:** local sojourn delay is the primary feedback variable.
3. **Separate feedback from prediction:** delay reports existing harm; rate deficit predicts a disturbance.
4. **Remove weak signals:** RTT is non-local, loss is late and endogenous, and utilization duplicates service information.
5. **Convert excess rate into time:** $(B-Q^{peak})/(A-S)$ shows whether overload is urgent.
6. **Gate prediction by confidence:** sparse or unbacklogged measurements cannot gain high authority.
7. **Use bounded nonlinear fusion:** the score stays within $[0,1]$ and avoids linear double counting.
8. **Keep states outside the control law:** labels explain behaviour without switching gains.

The proposed contribution is therefore not “five metrics with adaptive weights.” It is a delay-feedback AQM augmented by confidence- and headroom-gated rate-deficit feed-forward.

# 5. Hand-calculated numerical interval

## Given values

| Parameter or measurement | Value |
|---|---:|
| Control interval $\Delta$ | 0.005 s |
| Buffer capacity $B$ | 100,000 bytes |
| Link capacity $C$ | 10,000,000 bytes/s |
| Target/severe delay | 0.015 s / 0.030 s |
| Arrived/served bytes | 100,000 / 50,000 |
| Arrival/service samples | 64 / 64 |
| Peak queue | 80,000 bytes |
| Filtered sojourn | 0.0225 s |
| Backlogged and valid time | 0.005 s |

## Rates, confidence, and urgency

$$
A=\frac{100000}{0.005}=20{,}000{,}000\ \text{B/s},
\qquad
S=\frac{50000}{0.005}=10{,}000{,}000\ \text{B/s}.
$$

$$
E=A-S=10{,}000{,}000\ \text{B/s},
\qquad R=1.
$$

$$
c_A=c_S=1-e^{-64/32}=0.8646647168.
$$

Complete counter and backlog coverage gives

$$
c_r=0.8646647168.
$$

The remaining buffer and fill time are

$$
H=100000-80000=20000\ \text{bytes},
$$

$$
\tau_{fill}=\frac{20000}{10{,}000{,}000}=0.002\ \text{s}=2\ \text{ms}.
$$

Because 2 ms is below the 5 ms hard horizon,

$$
G=1,
\qquad
F=c_rRG=0.8646647168.
$$

## Delay, AHCI, and probability

$$
D=\frac{0.0225-0.015}{0.030-0.015}=0.5.
$$

With $\eta=0.5$,

$$
\begin{aligned}
AHCI
&=1-(1-0.5)(1-0.5\times0.8646647168)\\
&=0.7161661792.
\end{aligned}
$$

The signed delay error is

$$
e=\frac{0.0225-0.015}{0.015}=0.5.
$$

For the first interval, $e_{k-1}=0$:

$$
\begin{aligned}
\Delta p^*
&=0.015(0.5)+0.12(0.5)+0.015(0.8646647168)\\
&=0.0804699708.
\end{aligned}
$$

The upward slew limit is 0.05, so

$$
p=0.05.
$$

The state is SEVERE because predicted fill time is below one control interval. The C++ conformance test checks 19 values from this interval; all 19 match the hand calculation.

# 6. State and packet decision

The states are explanation labels only:

| State | Meaning |
|---|---|
| NORMAL | Low delay and no urgent predicted growth |
| WARNING | Delay is approaching target or prediction is present |
| CONGESTED | Delay remains above target |
| SEVERE | Severe delay, imminent fill, near-full queue, or overflow |

Hysteresis and dwell periods prevent rapid label changes. States do not change gains or probability limits.


For every arrival:

1. count offered traffic before the AQM decision;
2. drop as `DROP_OVERFLOW` if the packet cannot fit;
3. if effective probability is positive, draw $u\sim U[0,1)$; otherwise forward;
4. forward if $u\ge p_{effective}$;
5. if selected, mark ECN when possible; otherwise record `DROP_AQM`.

A work-conserving guard makes effective probability zero when delay and prediction are low and the queue contains at most two packets. At control ticks, a separate safety latch raises the stored probability after a 98% interval peak or overflow. The small-queue guard is then applied; the arrival-time occupancy check independently enforces the safety floor. See the specification for exact ordering.

# 7. C++ implementation and execution flow

| Class | What it does |
|---|---|
| `TrafficGenerator` | Creates deterministic steady, burst, sustained, and changing traffic |
| `Packet` | Stores size, creation/enqueue time, and ECN state |
| `FiniteQueue` | Byte-limited FIFO queue |
| `Router` | Runs arrival, service-completion, and control-tick events |
| `MetricCollector` | Collects raw measurements for each interval |
| `EWMA` | Smooths rate and delay observations |
| `MetricNormalizer` | Computes $D$, $R$, fill time, and $G$ |
| `AdaptiveWeightController` | Adapts only rate-confidence authority, not five weights |
| `AHCIEngine` | Runs the complete mathematical update |
| `CongestionStateMachine` | Produces telemetry labels |
| `DropDecisionEngine` | Makes seeded forward/mark/drop decisions |
| `MetricsRecorder` | Writes interval, packet, and summary CSV files |

## Router event order

When events have the same timestamp, the simulator processes:

1. service completion;
2. control-window update;
3. packet arrival.

This fixed order makes the simulator deterministic.

## AHCIEngine update order

At each control tick, the engine:

1. computes raw and filtered arrival/service rates;
2. obtains the filtered local sojourn delay;
3. calculates rate confidence;
4. calculates rate deficit and rate risk;
5. calculates remaining buffer, fill time, and urgency;
6. forms $F$, $D$, and the AHCI score;
7. updates bounded probability;
8. applies idle, small-queue, and safety rules;
9. updates the telemetry state;
10. records every intermediate value.

The same traffic sequence is replayed against AHCI-R, RED, CoDel, and PIE. Random seeds are deterministic, so a run can be repeated.

# 8. Baselines and experiment output

- **RED** uses filtered queue occupancy and configured thresholds.
- **CoDel** uses persistent local sojourn delay at dequeue.
- **PIE** adjusts probability using queue-delay error and delay trend.

These are simplified common-interface implementations for engineering validation. Publication-quality evaluation should verify them against authoritative implementations.

The simulator records throughput, loss, average and p95 RTT, queue occupancy, utilization, drop count, AHCI score, and state distribution. The interval CSV also records all intermediate AHCI-R calculations.

## Demonstration plots

![Queueing delay and queue occupancy](../validation/plots/01-delay-and-queue.png)

![AHCI score and probability](../validation/plots/02-score-and-probability.png)

![Offered/service rate and state](../validation/plots/03-state-and-rates.png)

These plots show internal response and traceability for one deterministic burst run. They are not proof that AHCI-R is superior to the baselines.

# 9. Stability, complexity, and limitations

## Stability protections

- matched EWMA filters for arrival and service;
- smoothed and bounded confidence;
- smooth headroom urgency;
- bounded probability and separate slew limits;
- anti-windup at probability bounds;
- idle decay and a small-queue guard;
- no state-dependent gain switching;
- safety hysteresis for near-full queues.

## Complexity

Packet arrival and departure processing are $O(1)$. Each control interval also performs a fixed number of operations, so it is $O(1)$. Controller state is $O(1)$ per queue. The FIFO and enqueue timestamps require $O(n)$ memory for $n$ queued packets.

## Honest novelty statement

AHCI-R does not claim novelty for multi-metric AQM, EWMA, delay measurement, rate mismatch, PI control, ECN, or hysteresis.

The proposed mechanism is:

> a router-local delay-feedback AQM augmented by positive rate-deficit feed-forward that is multiplicatively gated by measurement confidence and predicted time to buffer exhaustion.

The testable hypothesis is that this gating preserves useful early response during abrupt overload while reducing unnecessary signalling when measurements are weak or a short burst can be absorbed.

## What the current project demonstrates

- a coherent mathematical algorithm;
- deterministic C++20 implementation;
- complete internal traceability;
- $O(1)$ controller processing;
- one 19-value hand-calculation-to-code conformance test;
- a common platform for preliminary comparison.

It does **not** yet prove global stability, production readiness, universal gains, or superiority over all existing AQMs. Stronger evaluation requires multiple seeds, confidence intervals, parameter sweeps, ablation studies, authoritative baselines, and responsive TCP traffic.


## Source layout

The AHCI-R controller and shared queue primitives are in `src/algorithms.cpp`. Simplified RED, CoDel and PIE implementations and the algorithm factory are in `src/baselines.cpp`. The exact defaults and guard ordering are recorded in [the specification](AHCI-R-Specification.md).
