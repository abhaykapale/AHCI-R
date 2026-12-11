# AHCI-R

**Adaptive Hybrid Congestion Index — Revised**

An experimental Active Queue Management (AQM) algorithm, a deterministic C++20 network simulator, and a web-based interface for examining congestion control decisions at packet and control-interval level.

## Motivation

A growing router queue increases packet delay and can eventually cause buffer overflow. Delay-based congestion controllers respond to the queue that has already formed. AHCI-R investigates whether a reliable estimate of the difference between incoming and outgoing traffic rates can complement delay feedback during rapid changes in network load.

The algorithm uses router-local measurements rather than end-to-end RTT. Rate information is allowed to influence the controller only when measurement confidence and remaining buffer headroom justify it.

## Algorithm design

AHCI-R combines local packet sojourn-delay feedback with a confidence-gated rate-deficit feed-forward term. Its controller adjusts the probability of dropping or, when enabled, ECN-marking incoming packets.

| Component | Purpose |
| --- | --- |
| Delay feedback | Regulates local queueing delay around a configured target. |
| Rate deficit | Estimates queue growth from offered and served traffic rates. |
| Measurement confidence | Limits the influence of unreliable rate estimates. |
| Buffer headroom | Estimates time remaining before the queue fills. |
| Bounded probability controller | Adjusts mark/drop probability with slew limits and anti-windup. |
| Safety guards | Preserve work-conserving behavior and protect against buffer overflow. |

The feed-forward contribution is calculated as `F = c_r × R × G`, where `c_r` is measurement confidence, `R` is normalized positive rate deficit, and `G` is headroom urgency. The congestion index combines this contribution with normalized delay risk `D`:

```text
AHCI = 1 - (1 - D) × (1 - eta × F)
```

The NORMAL, WARNING, CONGESTED and SEVERE states are used for telemetry and interpretation, not for switching controller gains.

See the [AHCI-R specification](docs/AHCI-R-Specification.md) for the full mathematical formulation.

## System architecture

```mermaid
flowchart TD
    A[Traffic generator] --> B[C++ packet-level simulator]
    B --> C[Finite FIFO queue and router]
    C --> D[AQM controller]
    D --> C
    B --> E[Metrics and event recorder]
    E --> F[CSV traces]
    E --> G[JSONL event stream]
    G --> H[Node.js bridge]
    H -->|Server-Sent Events| I[React visualization and replay]
```

The C++ simulator is the source of truth for packet decisions and numerical results. The web application consumes its event stream and replays recorded events; it does not implement a separate congestion-control algorithm or generate mock simulation results.

### Simulation capabilities

- Byte-bounded FIFO queue with deterministic event ordering and link serialization.
- AHCI-R and simplified RED, CoDel and PIE baselines under a common algorithm interface.
- Identical offered packet streams across algorithms within the same run for controlled comparisons. Seeded runs are repeatable within a toolchain; C++ random distributions can differ across standard-library implementations.
- Four built-in traffic scenarios: `steady`, `burst`, `sustained` and `changing`.
- Seeded packet decisions, optional ECN marking, CSV metrics and JSONL telemetry.

### Visualization

The web interface provides a network flow diagram, synchronized performance charts, algorithm comparison panels, an AHCI-R controller inspector, packet decision timeline and replay controls. A presentation mode is available for demonstrations.

## Getting started

### Requirements

- C++20-compatible compiler and CMake 3.20+
- Node.js 22.18+ and npm 10+ (web interface)
- Python 3 and Matplotlib (optional validation plots)

### 1. Build and test the simulator

Run from the repository root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### 2. Run a simulation

```bash
./build/ahci_sim --scenario burst --algorithm AHCI-R --duration 10 --seed 42 --packet-trace --output output
```

To run all supported algorithms and scenarios:

```bash
./build/ahci_sim --scenario all --algorithm all --seed 42 --duration 20 --output output
```

Use `./build/ahci_sim --help` to inspect the available configuration options. On Windows, the executable may be located at `build/Release/ahci_sim.exe`, depending on the CMake generator.

### 3. Start the web interface

After building the simulator (run `npm install` once to resolve dependencies; no lockfile was present in the supplied project):

```bash
cd visualizer
npm install
npm run dev
```

Open [http://127.0.0.1:5173](http://127.0.0.1:5173). The backend runs on port `8787`. If the simulator is not at the default location, set `AHCI_SIM_PATH` to its absolute executable path before starting the application.

Optional backend settings are documented in [`visualizer/.env.example`](visualizer/.env.example). Copy it to `visualizer/.env`; the backend loads it at startup. Keep port 8787 when using the default frontend proxy.

For additional setup and API information, see the [visualizer documentation](visualizer/README.md).

## Validation

The repository includes deterministic simulation tests, event-stream tests and a mathematical conformance check against an independently hand-calculated controller interval.

The following plot is generated from the included 10-second burst experiment (seed 42, 100 Mbit/s link, 256,000-byte queue, 15 ms delay target).

![Queueing delay and queue occupancy during the burst experiment](validation/plots/01-delay-and-queue.png)

Additional plots: [congestion score and probability](validation/plots/02-score-and-probability.png) · [traffic rates and congestion states](validation/plots/03-state-and-rates.png).

To reproduce the plots from the included interval trace:

```bash
python3 scripts/plot_ahci.py validation/data/burst-AHCI-R-intervals.csv --output-dir validation/plots --target-ms 15 --burst-start 3 --burst-end 4
```

Simulation outputs include throughput, packet loss, RTT, queue occupancy, link utilization, ECN marks and detailed controller measurements. The included traces illustrate controller behavior and reproducibility; they do not establish superiority over other AQM algorithms.

## Repository structure

```text
.
├── include/ahci/       # Simulator and algorithm interfaces
├── src/                # C++ engine, traffic, metrics and telemetry
├── tests/              # Simulator and event-stream tests
├── docs/               # Algorithm design and research documentation
├── scripts/            # Validation plotting utilities
├── validation/         # Recorded traces, plots and conformance results
├── visualizer/
│   ├── backend/        # Node.js process bridge and event streaming
│   ├── frontend/       # React visualization and replay interface
│   └── scripts/        # Development startup utilities
└── CMakeLists.txt      # Build and test configuration
```

## Technology stack

C++20 · CMake · Python · Node.js · TypeScript · React · Vite · Tailwind CSS · Zustand · Recharts

## Documentation

| Document | Description |
| --- | --- |
| [AHCI-R specification](docs/AHCI-R-Specification.md) | Implemented equations, parameters and safety rules |
| [Implementation](docs/AHCI-R-Implementation.md) | Execution flow and controller structure |
| [Mathematical verification](docs/Mathematical-Verification.md) | One interval checked against 19 expected values |
| [References](docs/References.md) | Supporting literature |
| [Event protocol](visualizer/EVENT_PROTOCOL.md) | Simulator-to-visualizer contract |
| [Data provenance](visualizer/DATA_PROVENANCE.md) | Telemetry interpretation |
| [Team responsibilities](docs/Team-Responsibilities.md) | Module ownership and integration responsibilities |

## Scope and limitations

AHCI-R is a research prototype, not a production router implementation. The current simulator uses fixed-size packets and open-loop offered traffic; it does not model responsive TCP senders. The baseline implementations are simplified, and controller gains are experimental. Further evaluation with responsive transport traffic, reference AQM implementations and held-out parameter configurations is necessary before drawing comparative performance conclusions.

The visualization backend is intended for local use and should not be publicly exposed without authentication and resource limits.
