import type {
  Algorithm,
  AlgorithmData,
  IntervalUpdateEvent,
  SimulationEndEvent,
} from '../types/telemetry';

export const algorithmColors: Record<Algorithm, string> = {
  'AHCI-R': '#087f8c',
  RED: '#8a5c10',
  CoDel: '#51657a',
  PIE: '#8b4a63',
};

export function atTime<T extends { simulation_time: number }>(items: T[], time: number): T | null {
  let low = 0;
  let high = items.length - 1;
  let found: T | null = null;
  while (low <= high) {
    const middle = Math.floor((low + high) / 2);
    const item = items[middle];
    if (!item) break;
    if (item.simulation_time <= time + 1e-9) {
      found = item;
      low = middle + 1;
    } else {
      high = middle - 1;
    }
  }
  return found;
}

export function currentInterval(data: AlgorithmData, time: number): IntervalUpdateEvent | null {
  return atTime(data.intervals, time);
}

export function visibleSummary(
  data: AlgorithmData,
  time: number,
  duration: number,
): SimulationEndEvent | null {
  return time + 1e-9 >= duration ? data.end : null;
}

export function intervalRate(bytes: number, start: number, end: number): number | null {
  const duration = end - start;
  return duration > 0 ? bytes / duration : null;
}

export function offeredRate(event: IntervalUpdateEvent | null): number | null {
  if (!event) return null;
  return event.raw_arrival_rate ?? intervalRate(event.arrived_bytes, event.interval_start, event.interval_end);
}

export function serviceRate(event: IntervalUpdateEvent | null): number | null {
  if (!event) return null;
  return event.raw_service_rate ?? intervalRate(event.served_bytes, event.interval_start, event.interval_end);
}

export function queueDelay(event: IntervalUpdateEvent | null): number | null {
  if (!event) return null;
  if (event.algorithm === 'AHCI-R') return event.filtered_sojourn;
  if (event.algorithm === 'CoDel') return event.codel_sojourn;
  if (event.algorithm === 'PIE') return event.pie_queue_delay;
  return null;
}

export function dropProbability(event: IntervalUpdateEvent | null): number | null {
  if (!event) return null;
  if (event.algorithm === 'AHCI-R') return event.effective_probability;
  if (event.algorithm === 'RED') return event.red_probability;
  if (event.algorithm === 'PIE') return event.pie_probability;
  return null;
}

export function cumulative(
  intervals: IntervalUpdateEvent[],
  time: number,
  field: 'arrived_packets' | 'aqm_drops' | 'overflow_drops' | 'ecn_marks',
): number {
  let total = 0;
  for (const interval of intervals) {
    if (interval.simulation_time > time + 1e-9) break;
    total += interval[field];
  }
  return total;
}

export function formatRate(bytesPerSecond: number | null): string {
  if (bytesPerSecond === null || !Number.isFinite(bytesPerSecond)) return 'N/A';
  return `${(bytesPerSecond * 8 / 1_000_000).toFixed(2)} Mbps`;
}

export function formatDelay(seconds: number | null): string {
  if (seconds === null || !Number.isFinite(seconds)) return 'N/A';
  return `${(seconds * 1000).toFixed(2)} ms`;
}

export function formatPercent(value: number | null): string {
  if (value === null || !Number.isFinite(value)) return 'N/A';
  return `${(value * 100).toFixed(1)}%`;
}

export function formatProbability(value: number | null): string {
  if (value === null || !Number.isFinite(value)) return 'N/A';
  return value.toFixed(3);
}

export function formatBytes(bytes: number | null): string {
  if (bytes === null || !Number.isFinite(bytes)) return 'N/A';
  if (bytes >= 1_000_000) return `${(bytes / 1_000_000).toFixed(2)} MB`;
  return `${(bytes / 1000).toFixed(1)} KB`;
}
