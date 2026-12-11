# Team Responsibilities

Both members own core networking work. This is an ownership and review plan for the supplied project; an import commit does not establish who originally authored the code.

| Member | Role | Core responsibilities |
| --- | --- | --- |
| Member 1 — you | Algorithm Design and Congestion Control Engineer | AHCI-R mathematical model, confidence and urgency gates, incremental probability controller, queue primitives, guard behavior and numerical conformance |
| Member 2 — teammate | Network Simulation and Performance Evaluation Engineer | Packet event scheduling, link serialization, traffic scenarios, RED/CoDel/PIE comparison implementations, metric collection, telemetry and visualizer integration |

## Member 1 files

- `src/algorithms.cpp`, `src/conformance.cpp`
- `include/ahci/algorithms.hpp`, `include/ahci/core.hpp`, `include/ahci/types.hpp`
- `tests/test_main.cpp`
- Root `CMakeLists.txt`, `.gitignore`, `README.md`
- `docs/` and `validation/hand-calculated-interval-verification.csv`

Member 1 maintains shared data structures and the build contract. Member 2 reviews changes to the baseline declarations and simulation data structures in the shared headers. The existing combined C++ test suite remains with Member 1; simulation assertions should be reviewed by Member 2.

## Member 2 files

- `src/baselines.cpp`, `src/simulator.cpp`, `src/traffic.cpp`, `src/metrics.cpp`, `src/event_stream.cpp`, `src/main.cpp`
- `include/ahci/simulator.hpp`, `include/ahci/traffic.hpp`, `include/ahci/metrics.hpp`, `include/ahci/event_stream.hpp`
- `tests/test_event_stream.py`, `scripts/plot_ahci.py`
- `validation/data/`, `validation/plots/`
- Entire `visualizer/`, including workspace/build manifests and `.env.example`

The baseline implementations were moved unchanged from `algorithms.cpp` into `baselines.cpp` to make this module boundary explicit. The algorithm factory resides with the baselines.

## Joint integration

Review probability semantics, units, event ordering and parameter propagation together. Member 1 reviews the simulator's measurements against the equations. Member 2 reviews the controller telemetry against CSV and JSONL output. Run CTest, the backend integration tests and the web build on the combined checkout before merging to `main`.

The two member ZIPs contain disjoint repository paths. Their union exactly reconstructs the final ZIP. Each is a partial contribution package and depends on the other; neither is a standalone build. Use an integration branch so partial imports do not become the published `main` branch. Exact PowerShell commands are in [Git Upload](Git-Upload.md).
