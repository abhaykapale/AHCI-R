import { useEffect } from 'react';
import { useSimulationStore } from '../store/simulationStore';

export function usePlaybackClock(): void {
  const playing = useSimulationStore((state) => state.playing);
  const advance = useSimulationStore((state) => state.advance);

  useEffect(() => {
    if (!playing) return undefined;
    let previous = performance.now();
    let frame = 0;
    const tick = (now: number): void => {
      const elapsed = (now - previous) / 1000;
      if (elapsed >= 1 / 30) {
        previous = now;
        advance(Math.min(0.1, elapsed));
      }
      frame = requestAnimationFrame(tick);
    };
    frame = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(frame);
  }, [advance, playing]);
}
