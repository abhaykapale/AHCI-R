import { useSimulationStore } from '../store/simulationStore';

const speeds = [0.25, 0.5, 1, 2, 5];

export function TopBar() {
  const scenario = useSimulationStore((state) => state.config.scenario);
  const seed = useSimulationStore((state) => state.config.seed);
  const currentTime = useSimulationStore((state) => state.currentTime);
  const speed = useSimulationStore((state) => state.speed);
  const playing = useSimulationStore((state) => state.playing);
  const bridgeStatus = useSimulationStore((state) => state.bridgeStatus);
  const presentationMode = useSimulationStore((state) => state.presentationMode);
  const startSimulation = useSimulationStore((state) => state.startSimulation);
  const pause = useSimulationStore((state) => state.pause);
  const resume = useSimulationStore((state) => state.resume);
  const resetReplay = useSimulationStore((state) => state.resetReplay);
  const setSpeed = useSimulationStore((state) => state.setSpeed);
  const togglePresentationMode = useSimulationStore((state) => state.togglePresentationMode);
  const runState = useSimulationStore((state) => state.runState());

  return (
    <header className="topbar">
      <div className="topbar__identity">
        <strong>AHCI-R SIMULATOR</strong>
        <span>Adaptive Hybrid Congestion Index</span>
      </div>
      <dl className="topbar__status">
        <div><dt>SCENARIO</dt><dd>{scenario.toUpperCase()}</dd></div>
        <div><dt>TIME</dt><dd>{currentTime.toFixed(3)} s</dd></div>
        <div><dt>STATE</dt><dd className={`run-state run-state--${runState.toLowerCase()}`}>{runState}</dd></div>
        <div><dt>SEED</dt><dd>{seed}</dd></div>
      </dl>
      <div className="topbar__controls">
        <button type="button" onClick={() => void startSimulation()} disabled={bridgeStatus === 'generating'}>Start</button>
        <button type="button" onClick={pause} disabled={!playing}>Pause</button>
        <button type="button" onClick={resume} disabled={playing || bridgeStatus !== 'ready'}>Resume</button>
        <button type="button" onClick={resetReplay} disabled={bridgeStatus !== 'ready'}>Reset</button>
        <label className="speed-control">
          <span>Speed</span>
          <select value={speed} onChange={(event) => setSpeed(Number(event.target.value))}>
            {speeds.map((value) => <option key={value} value={value}>{value}×</option>)}
          </select>
        </label>
        <button
          type="button"
          className={presentationMode ? 'is-active' : ''}
          onClick={togglePresentationMode}
        >
          Presentation
        </button>
      </div>
    </header>
  );
}
