import { useSimulationStore } from '../store/simulationStore';
import {
  cumulative,
  currentInterval,
  formatBytes,
  formatDelay,
  formatPercent,
  formatRate,
  offeredRate,
  queueDelay,
  serviceRate,
  visibleSummary,
} from '../utils/telemetry';
import { Metric, SectionHeader } from './common';

export function LiveMetrics() {
  const currentTime = useSimulationStore((state) => state.currentTime);
  const duration = useSimulationStore((state) => state.config.duration);
  const selectedAlgorithm = useSimulationStore((state) => state.selectedAlgorithm);
  const data = useSimulationStore((state) => state.data[selectedAlgorithm]);
  const interval = currentInterval(data, currentTime);
  const summary = visibleSummary(data, currentTime, duration);
  const arrivals = cumulative(data.intervals, currentTime, 'arrived_packets');
  const losses = cumulative(data.intervals, currentTime, 'aqm_drops') +
    cumulative(data.intervals, currentTime, 'overflow_drops');
  const lossFraction = arrivals > 0 ? losses / arrivals : null;
  const service = serviceRate(interval);
  const capacity = data.start?.link_bandwidth_bytes_per_second ?? null;
  const utilization = service !== null && capacity ? Math.min(1, service / capacity) : null;

  return (
    <section className="metrics-panel">
      <SectionHeader title="LIVE METRICS" detail="selected algorithm / current interval" />
      <div className="metric-grid">
        <Metric label="OFFERED RATE" value={formatRate(offeredRate(interval))} />
        <Metric label="SERVICE RATE" value={formatRate(service)} />
        <Metric label="QUEUE" value={formatPercent(interval?.queue_fraction ?? null)} tone={(interval?.queue_fraction ?? 0) > 0.8 ? 'warning' : 'default'} />
        <Metric label="QUEUE BYTES" value={formatBytes(interval?.queue_bytes ?? null)} />
        <Metric label="QUEUE PACKETS" value={interval ? String(interval.queue_packets) : 'N/A'} />
        <Metric label="QUEUEING DELAY" value={formatDelay(queueDelay(interval))} />
        <Metric label="UTILIZATION" value={formatPercent(utilization)} />
        <Metric label="PACKET LOSS" value={formatPercent(lossFraction)} tone={(lossFraction ?? 0) > 0 ? 'danger' : 'default'} />
        <Metric label="THROUGHPUT" value={summary ? `${summary.throughput_mbps.toFixed(2)} Mbps` : 'N/A'} />
      </div>
    </section>
  );
}
