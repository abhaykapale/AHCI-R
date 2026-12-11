import { ALGORITHMS } from '../types/telemetry';
import { useSimulationStore } from '../store/simulationStore';
import {
  cumulative,
  currentInterval,
  dropProbability,
  formatDelay,
  formatPercent,
  formatProbability,
  queueDelay,
  serviceRate,
  visibleSummary,
} from '../utils/telemetry';
import { SectionHeader, StateText } from './common';

export function AlgorithmComparison() {
  const data = useSimulationStore((state) => state.data);
  const currentTime = useSimulationStore((state) => state.currentTime);
  const duration = useSimulationStore((state) => state.config.duration);
  const selected = useSimulationStore((state) => state.selectedAlgorithm);
  const select = useSimulationStore((state) => state.setSelectedAlgorithm);

  return (
    <section className="comparison-panel">
      <SectionHeader title="ALGORITHM COMPARISON" detail="identical offered packet stream · no ranking" />
      <div className="algorithm-grid">
        {ALGORITHMS.map((algorithm) => {
          const algorithmData = data[algorithm];
          const interval = currentInterval(algorithmData, currentTime);
          const summary = visibleSummary(algorithmData, currentTime, duration);
          const drops = cumulative(algorithmData.intervals, currentTime, 'aqm_drops');
          const overflow = cumulative(algorithmData.intervals, currentTime, 'overflow_drops');
          const service = serviceRate(interval);
          const capacity = algorithmData.start?.link_bandwidth_bytes_per_second ?? null;
          const utilization = service !== null && capacity ? Math.min(1, service / capacity) : null;
          return (
            <button
              type="button"
              key={algorithm}
              className={`algorithm-panel ${selected === algorithm ? 'algorithm-panel--selected' : ''}`}
              onClick={() => select(algorithm)}
            >
              <header><strong>{algorithm}</strong><StateText value={interval?.state ?? null} /></header>
              <dl>
                <div><dt>Queue</dt><dd>{formatPercent(interval?.queue_fraction ?? null)}</dd></div>
                <div><dt>Delay</dt><dd>{formatDelay(queueDelay(interval))}</dd></div>
                <div><dt>Probability</dt><dd>{formatProbability(dropProbability(interval))}</dd></div>
                <div><dt>AQM drops</dt><dd>{drops}</dd></div>
                <div><dt>Overflow</dt><dd>{overflow}</dd></div>
                <div><dt>Throughput</dt><dd>{summary ? `${summary.throughput_mbps.toFixed(2)} Mbps` : 'N/A'}</dd></div>
                <div><dt>Utilization</dt><dd>{formatPercent(utilization)}</dd></div>
              </dl>
            </button>
          );
        })}
      </div>
    </section>
  );
}
