# AHCI-R Visualization Application

This application is a visualization and deterministic replay layer for the existing C++20 simulator. It does not implement congestion control in TypeScript and has no default mock-data mode.

```text
C++ simulator --stream-json
        │
        ▼
Node bridge (validation, raw retention, SSE)
        │
        ▼
React replay clock and engineering interface
```

The event contract is defined in [EVENT_PROTOCOL.md](EVENT_PROTOCOL.md).

## Requirements

- CMake 3.20 or newer
- C++20 compiler
- Node.js 22.18 or newer
- npm 10 or newer

## 1. Build and test the simulator

From the repository root:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The backend expects `build/ahci_sim` by default. To use another path, set `AHCI_SIM_PATH` to the absolute executable path.

## 2. Install the web dependencies

```bash
cd visualizer
npm install
```

Optional configuration: copy `.env.example` to `.env` in this directory. The backend dev/start commands load it automatically. Set `AHCI_SIM_PATH` for Windows builds (for example `C:/path/to/AHCI-R/build/Release/ahci_sim.exe`). No API keys or passwords are required.

No dependency lockfile was supplied. Run `npm install` to resolve dependencies and generate `package-lock.json`, then commit it; subsequent installations can use `npm ci`.

The frontend dependencies are React, TypeScript, Vite, Tailwind CSS, Zustand, Recharts, and Framer Motion. The backend uses only Node built-ins at runtime.

## 3. Verify the web application

```bash
npm run typecheck
npm run test
npm run build
```

`npm run test` validates JSONL splitting, protocol rejection, and exact simulator argument construction. The repository-level C++ tests separately verify deterministic JSON, packet identity, ordering, timestamps, and unchanged CSV output.

## 4. Run the complete system

```bash
npm run dev
```

Open `http://127.0.0.1:5173`. The Vite development server proxies `/api` to the bridge on `http://127.0.0.1:8787`.

Two-terminal alternative:

```bash
# Terminal 1
cd visualizer
npm run dev:backend

# Terminal 2
cd visualizer
npm run dev:frontend
```

Windows PowerShell uses the same commands. If the simulator executable is in a different location:

```powershell
$env:AHCI_SIM_PATH = "C:\absolute\path\to\ahci_sim.exe"
npm run dev
```

## Demonstration workflow

1. Select **NORMAL NETWORK** and press **Start**.
2. Let the deterministic replay show low queue occupancy.
3. Select **SHORT BURST** and press **Start** again.
4. Observe the queue, delay, rate deficit, headroom urgency, AHCI score, controller probability, and packet decisions.
5. Use the algorithm panels and synchronized charts to inspect AHCI-R, RED, CoDel, and PIE without ranking them.
6. Select a non-forward event in the event timeline to inspect the packet and, for AHCI-R, the matching controller interval.
7. Enable **Presentation** to use the single-screen 1080p layout.

Changing a configuration control does not fabricate a browser-side response. It changes the arguments used the next time the C++ process starts.

## Data integrity

- `simulation_start`, interval, packet-decision, and end values are parsed directly from simulator JSONL.
- The backend invokes the executable without a shell and validates configuration ranges and event types.
- Every raw JSON line is retained in `backend/.data/<session>/events.jsonl`.
- Interval telemetry, all drops, overflow drops, ECN marks, starts, and summaries are retained for visualization.
- High-volume forwarded packets use a deterministic display sample of at most four real packets per 10 ms per algorithm. No visual packet is synthesized.
- The canvas interpolates only packet position between real timestamps.
- Offered/service rates for baselines are derived from the simulator's interval byte counters and exact interval bounds.
- Interval utilization is derived from the real served-byte rate and the capacity reported by `simulation_start`.
- RED delay and CoDel continuous probability remain **N/A** because those quantities are not provided or not meaningful.
- Final throughput and RTT are displayed only when the playhead reaches `simulation_end`.

## Backend endpoints

| Endpoint | Purpose |
|---|---|
| `GET /api/health` | Confirms that the C++ executable is available |
| `POST /api/simulations` | Validates configuration and starts the simulator |
| `GET /api/simulations/:id` | Returns bridge/session status |
| `GET /api/simulations/:id/events` | SSE visualization stream |
| `GET /api/simulations/:id/events.jsonl` | Downloads the complete raw simulator stream after completion |

## Presentation mode

Presentation mode hides configuration, backend identifiers, the detailed packet inspector, and the secondary live-metric block. It places the network flow, AHCI controller, event timeline, comparison panels, and synchronized graphs on one desktop canvas. It is designed for 1920×1080 and remains usable at 1440×900 and 1280×720.

## Production note

This is a local academic tool. If deployed beyond localhost, add authentication, process quotas, session expiration, and a restricted output directory before exposing the simulator bridge to untrusted users.
