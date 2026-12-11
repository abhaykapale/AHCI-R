import { useMemo } from 'react';
import {
  CartesianGrid,
  Line,
  LineChart,
  ReferenceArea,
  ReferenceLine,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from 'recharts';
import { useSimulationStore } from '../store/simulationStore';
import { ALGORITHMS, type Algorithm } from '../types/telemetry';
import { algorithmColors, dropProbability, queueDelay } from '../utils/telemetry';
import { SectionHeader } from './common';

type ChartRow = Record<string, number | null> & { time: number };

const keys = {
  queue: (algorithm: Algorithm) => `${algorithm}_queue`,
  delay: (algorithm: Algorithm) => `${algorithm}_delay`,
  probability: (algorithm: Algorithm) => `${algorithm}_probability`,
};

export function ComparisonCharts() {
  const data = useSimulationStore((state) => state.data);
  const currentTime = useSimulationStore((state) => state.currentTime);
  const config = useSimulationStore((state) => state.config);
  const visible = useSimulationStore((state) => state.visibleAlgorithms);
  const toggle = useSimulationStore((state) => state.toggleAlgorithm);

  const chartData = useMemo(() => {
    const rows = new Map<string, ChartRow>();
    for (const algorithm of ALGORITHMS) {
      for (const interval of data[algorithm].intervals) {
        if (interval.simulation_time > currentTime + 1e-9) break;
        const rounded = interval.simulation_time.toFixed(6);
        const row: ChartRow = rows.get(rounded) ?? { time: interval.simulation_time };
        row[keys.queue(algorithm)] = interval.queue_fraction * 100;
        const delay = queueDelay(interval);
        row[keys.delay(algorithm)] = delay === null ? null : delay * 1000;
        row[keys.probability(algorithm)] = dropProbability(interval);
        rows.set(rounded, row);
      }
    }
    return [...rows.values()].sort((left, right) => left.time - right.time);
  }, [currentTime, data]);

  const burst = config.scenario === 'burst'
    ? <ReferenceArea x1={config.burst_start} x2={config.burst_start + config.burst_duration} fill="#b56613" fillOpacity={0.08} />
    : null;

  const lines = (metric: keyof typeof keys) => ALGORITHMS.map((algorithm) => visible[algorithm] ? (
    <Line
      key={algorithm}
      dataKey={keys[metric](algorithm)}
      name={keys[metric](algorithm)}
      stroke={algorithmColors[algorithm]}
      strokeWidth={algorithm === 'AHCI-R' ? 1.8 : 1.3}
      dot={false}
      isAnimationActive={false}
      connectNulls={false}
    />
  ) : null);

  return (
    <section className="charts-panel">
      <SectionHeader title="SYNCHRONIZED TIMELINE" detail="common simulation clock and scales" />
      <div className="chart-toggles">
        {ALGORITHMS.map((algorithm) => (
          <label key={algorithm} style={{ borderColor: algorithmColors[algorithm] }}>
            <input type="checkbox" checked={visible[algorithm]} onChange={() => toggle(algorithm)} />
            {algorithm}
          </label>
        ))}
      </div>
      <div className="chart-row">
        <span className="chart-row__label">QUEUE OCCUPANCY</span>
        <ResponsiveContainer width="100%" height={124}>
          <LineChart data={chartData} syncId="ahci-clock" margin={{ top: 6, right: 16, bottom: 2, left: 0 }}>
            <CartesianGrid stroke="#e1e5e8" vertical={false} />
            <XAxis dataKey="time" type="number" domain={[0, config.duration]} tickFormatter={(v: number) => `${v.toFixed(1)}s`} tick={{ fontSize: 10 }} />
            <YAxis domain={[0, 100]} tickFormatter={(v: number) => `${v}%`} width={42} tick={{ fontSize: 10 }} />
            <Tooltip contentStyle={{ border: '1px solid #8f9ba5', borderRadius: 0, fontSize: 10 }} />
            {burst}<ReferenceLine x={currentTime} stroke="#20262d" strokeWidth={1} />{lines('queue')}
          </LineChart>
        </ResponsiveContainer>
      </div>
      <div className="chart-row">
        <span className="chart-row__label">QUEUEING DELAY</span>
        <ResponsiveContainer width="100%" height={124}>
          <LineChart data={chartData} syncId="ahci-clock" margin={{ top: 6, right: 16, bottom: 2, left: 0 }}>
            <CartesianGrid stroke="#e1e5e8" vertical={false} />
            <XAxis dataKey="time" type="number" domain={[0, config.duration]} tickFormatter={(v: number) => `${v.toFixed(1)}s`} tick={{ fontSize: 10 }} />
            <YAxis domain={[0, 'auto']} tickFormatter={(v: number) => `${v}ms`} width={42} tick={{ fontSize: 10 }} />
            <Tooltip contentStyle={{ border: '1px solid #8f9ba5', borderRadius: 0, fontSize: 10 }} />
            {burst}<ReferenceLine x={currentTime} stroke="#20262d" strokeWidth={1} />{lines('delay')}
          </LineChart>
        </ResponsiveContainer>
      </div>
      <div className="chart-row">
        <span className="chart-row__label">DROP / MARK PROBABILITY</span>
        <ResponsiveContainer width="100%" height={124}>
          <LineChart data={chartData} syncId="ahci-clock" margin={{ top: 6, right: 16, bottom: 2, left: 0 }}>
            <CartesianGrid stroke="#e1e5e8" vertical={false} />
            <XAxis dataKey="time" type="number" domain={[0, config.duration]} tickFormatter={(v: number) => `${v.toFixed(1)}s`} tick={{ fontSize: 10 }} />
            <YAxis domain={[0, 1]} width={42} tick={{ fontSize: 10 }} />
            <Tooltip contentStyle={{ border: '1px solid #8f9ba5', borderRadius: 0, fontSize: 10 }} />
            {burst}<ReferenceLine x={currentTime} stroke="#20262d" strokeWidth={1} />{lines('probability')}
          </LineChart>
        </ResponsiveContainer>
      </div>
    </section>
  );
}
