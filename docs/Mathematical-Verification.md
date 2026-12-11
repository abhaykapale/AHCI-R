# AHCI-R Hand-Calculated Conformance Interval

This example verifies that the C++ implementation follows the approved equations for one complete control interval. It is a mathematical conformance test, not a performance result.

The executable `ahci_conformance` calculates the same interval through `AHCIEngine`, compares every value with the independent calculation below, and returns failure if any value exceeds its stated numerical tolerance. Its generated comparison is stored in [../validation/hand-calculated-interval-verification.csv](../validation/hand-calculated-interval-verification.csv).

## 1. Configuration

| Parameter | Value |
|---|---:|
| Control interval `Δ` | `0.005 s` |
| Buffer capacity `B` | `100,000 bytes` |
| Link capacity `C` | `10,000,000 bytes/s` |
| Target delay `d_t` | `0.015 s` |
| Severe delay `d_s` | `0.030 s` |
| Rate-risk saturation `r_max` | `1` |
| Feed-forward cap `η` | `0.5` |
| `K_I` | `0.015` |
| `K_P` | `0.12` |
| `K_F` | `0.015` |
| Upward probability slew | `0.05` per interval |

This is the first valid interval, so the arrival-rate, service-rate, delay, and confidence EWMAs initialize from their first observations.

## 2. Raw interval measurements

| Measurement | Value |
|---|---:|
| Arrived bytes | `100,000` |
| Served bytes | `50,000` |
| Arrival samples `N_A` | `64` |
| Service samples `N_S` | `64` |
| Backlogged time | `0.005 s` |
| Valid counter time | `0.005 s` |
| Queue peak | `80,000 bytes` |
| Queue end | `80,000 bytes` |
| Local sojourn sample | `0.0225 s` |

## 3. Arrival and service rates

The raw rates are:

\[
A=\frac{100000}{0.005}=20{,}000{,}000\ \text{bytes/s},
\]

\[
S=\frac{50000}{0.005}=10{,}000{,}000\ \text{bytes/s}.
\]

Because this is the first interval:

\[
\hat A=20{,}000{,}000,
\qquad
\hat S=10{,}000{,}000\ \text{bytes/s}.
\]

The positive rate deficit is:

\[
E=\max(0,\hat A-\hat S)=10{,}000{,}000\ \text{bytes/s}.
\]

The normalized rate risk is:

\[
R=\operatorname{clip}\left(\frac{E}{C r_{max}}\right)
=\operatorname{clip}\left(\frac{10{,}000{,}000}{10{,}000{,}000}\right)=1.
\]

## 4. Rate confidence

With sample targets `N_A^*=N_S^*=32`:

\[
c_A=1-e^{-64/32}=1-e^{-2}=0.864664716763387,
\]

\[
c_S=1-e^{-64/32}=0.864664716763387.
\]

Counter coverage and backlog coverage are complete:

\[
c_T=\frac{0.005}{0.005}=1,
\qquad
c_B=\sqrt{\frac{0.005}{0.005}}=1.
\]

Therefore:

\[
c_r^*=c_T\sqrt{c_Ac_S}c_B
=0.864664716763387.
\]

The confidence controller initializes to this first target:

\[
c_r=0.864664716763387.
\]

## 5. Predicted buffer headroom

Remaining buffer capacity is:

\[
H=B-Q^{peak}=100000-80000=20000\ \text{bytes}.
\]

Predicted time to fill is:

\[
\tau_{fill}=\frac{H}{E}
=\frac{20000}{10{,}000{,}000}
=0.002\ \text{s}.
\]

The hard horizon is `T_h=Δ=0.005 s` and the guard horizon is `T_g=3Δ=0.015 s`. Because `τ_fill≤T_h`, smooth headroom urgency saturates:

\[
G=1.
\]

The confidence- and headroom-gated feed-forward evidence is:

\[
F=c_rRG
=0.864664716763387\times1\times1
=0.864664716763387.
\]

## 6. Delay evidence

The first filtered sojourn value is the first valid sample:

\[
\hat d=0.0225\ \text{s}.
\]

The normalized signed delay error is:

\[
e=\frac{\hat d-d_t}{d_t}
=\frac{0.0225-0.015}{0.015}
=0.5.
\]

Delay risk is:

\[
D=\operatorname{clip}\left(
\frac{\hat d-d_t}{d_s-d_t}
\right)
=\frac{0.0225-0.015}{0.030-0.015}
=0.5.
\]

## 7. AHCI score

\[
AHCI=1-(1-D)(1-\eta F).
\]

Substitution gives:

\[
AHCI
=1-(1-0.5)
\left(1-0.5\times0.864664716763387\right)
=0.716166179190847.
\]

## 8. Probability controller

Because this is the first interval, `e_{k-1}=0`:

\[
\Delta e=e_k-e_{k-1}=0.5.
\]

The unconstrained increment is:

\[
\begin{aligned}
\Delta p^*
&=K_Ie+K_P\Delta e+K_FF\\
&=(0.015)(0.5)+(0.12)(0.5)
 +(0.015)(0.864664716763387)\\
&=0.080469970751451.
\end{aligned}
\]

The approved upward slew limit is `0.05`, so:

\[
\Delta p=\min(0.080469970751451,0.05)=0.05.
\]

Starting from `p_0=0`:

\[
p_1=0.05.
\]

The work-conserving guard is inactive because delay exceeds half the target. The effective probability is therefore:

\[
p_{effective}=0.05.
\]

## 9. Telemetry state

The predicted fill time is below the one-interval hard horizon:

\[
\tau_{fill}=0.002\le T_h=0.005.
\]

The telemetry state is therefore:

```text
SEVERE
```

This state does not change controller gains or probability limits; it only describes the physical condition.

## 10. Verification result

The generated CSV checks 19 values. All C++ values match the hand calculation within the declared tolerances. The command is:

```bash
./build/ahci_conformance validation/hand-calculated-interval-verification.csv
```

Any mismatch causes a non-zero exit status, so the check can run in CTest or continuous integration.
