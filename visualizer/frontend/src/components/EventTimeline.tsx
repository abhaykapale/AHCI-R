import { useMemo } from 'react';
import { useSimulationStore } from '../store/simulationStore';
import type { PacketDecisionEvent } from '../types/telemetry';
import { SectionHeader } from './common';

interface TimelineItem {
  id: string;
  time: number;
  label: string;
  detail: string;
  packet?: PacketDecisionEvent;
}

export function EventTimeline() {
  const currentTime = useSimulationStore((state) => state.currentTime);
  const config = useSimulationStore((state) => state.config);
  const data = useSimulationStore((state) => state.data);
  const setSelectedPacket = useSimulationStore((state) => state.setSelectedPacket);
  const setSelectedAlgorithm = useSimulationStore((state) => state.setSelectedAlgorithm);

  const items = useMemo(() => {
    const result: TimelineItem[] = [];
    if (config.scenario === 'burst' && config.burst_start <= currentTime) {
      result.push({ id: 'burst-start', time: config.burst_start, label: 'CONFIGURED BURST START', detail: `${config.burst_multiplier.toFixed(2)}× offered load segment` });
    }
    const intervals = data['AHCI-R'].intervals;
    let previous = intervals[0];
    for (const interval of intervals) {
      if (interval.simulation_time > currentTime) break;
      if (previous) {
        if ((previous.headroom_urgency ?? 0) < 0.5 && (interval.headroom_urgency ?? 0) >= 0.5) {
          result.push({ id: `headroom-${interval.time}`, time: interval.time, label: 'HEADROOM URGENCY INCREASE', detail: `urgency ${(interval.headroom_urgency ?? 0).toFixed(3)}` });
        }
        if ((previous.rate_deficit ?? 0) <= 0 && (interval.rate_deficit ?? 0) > 0) {
          result.push({ id: `deficit-${interval.time}`, time: interval.time, label: 'POSITIVE RATE DEFICIT', detail: 'filtered arrival exceeds service' });
        }
        if ((previous.ahci_score ?? 0) < 0.25 && (interval.ahci_score ?? 0) >= 0.25) {
          result.push({ id: `score-${interval.time}`, time: interval.time, label: 'AHCI SCORE INCREASE', detail: `score ${(interval.ahci_score ?? 0).toFixed(3)}` });
        }
        if (previous.state !== interval.state) {
          result.push({ id: `state-${interval.time}`, time: interval.time, label: `STATE → ${interval.state ?? 'N/A'}`, detail: 'telemetry classification transition' });
        }
        if (previous.queue_fraction > 0.5 && interval.queue_fraction < 0.1) {
          result.push({ id: `recovery-${interval.time}`, time: interval.time, label: 'QUEUE RECOVERY', detail: `${(interval.queue_fraction * 100).toFixed(1)}% occupancy` });
        }
      }
      previous = interval;
    }
    for (const algorithm of Object.keys(data) as Array<keyof typeof data>) {
      for (const packet of data[algorithm].decisions) {
        if (packet.simulation_time > currentTime) break;
        if (packet.action === 'FORWARD') continue;
        result.push({
          id: `${algorithm}-${packet.packet_id}-${packet.simulation_time}`,
          time: packet.simulation_time,
          label: `${algorithm} · ${packet.action}`,
          detail: `packet #${packet.packet_id}`,
          packet,
        });
      }
    }
    return result.sort((left, right) => right.time - left.time).slice(0, 14);
  }, [config, currentTime, data]);

  return (
    <section className="timeline-panel">
      <SectionHeader title="EVENT TIMELINE" detail="derived only from configuration and telemetry transitions" />
      <div className="event-list">
        {items.length === 0 ? <p className="empty-state">No derived event has occurred at the current playhead.</p> : items.map((item) => (
          <button
            type="button"
            key={item.id}
            onClick={() => {
              if (item.packet) {
                setSelectedAlgorithm(item.packet.algorithm);
                setSelectedPacket(item.packet);
              }
            }}
            disabled={!item.packet}
          >
            <time>{item.time.toFixed(3)} s</time>
            <strong>{item.label}</strong>
            <span>{item.detail}</span>
          </button>
        ))}
      </div>
    </section>
  );
}
