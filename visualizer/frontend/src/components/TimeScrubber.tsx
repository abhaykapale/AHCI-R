import { useSimulationStore } from '../store/simulationStore';

export function TimeScrubber() {
  const currentTime = useSimulationStore((state) => state.currentTime);
  const duration = useSimulationStore((state) => state.config.duration);
  const playing = useSimulationStore((state) => state.playing);
  const bridgeStatus = useSimulationStore((state) => state.bridgeStatus);
  const pause = useSimulationStore((state) => state.pause);
  const resume = useSimulationStore((state) => state.resume);
  const seek = useSimulationStore((state) => state.seek);

  return (
    <div className="scrubber">
      <button type="button" onClick={playing ? pause : resume} disabled={bridgeStatus !== 'ready'}>
        {playing ? 'Pause' : 'Play'}
      </button>
      <span className="scrubber__time">{currentTime.toFixed(3)} s</span>
      <input
        aria-label="Simulation time"
        type="range"
        min={0}
        max={duration}
        step={0.001}
        value={currentTime}
        disabled={bridgeStatus !== 'ready'}
        onChange={(event) => seek(Number(event.target.value))}
      />
      <span className="scrubber__time">{duration.toFixed(3)} s</span>
    </div>
  );
}
