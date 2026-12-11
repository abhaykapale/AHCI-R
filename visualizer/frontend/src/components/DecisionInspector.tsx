import { useMemo } from 'react';
import { useSimulationStore } from '../store/simulationStore';
import { atTime, currentInterval, formatBytes, formatProbability } from '../utils/telemetry';
import { SectionHeader } from './common';

export function DecisionInspector() {
  const currentTime = useSimulationStore((state) => state.currentTime);
  const selectedAlgorithm = useSimulationStore((state) => state.selectedAlgorithm);
  const selectedPacket = useSimulationStore((state) => state.selectedPacket);
  const data = useSimulationStore((state) => state.data);
  const packet = selectedPacket?.algorithm === selectedAlgorithm
    ? selectedPacket
    : atTime(data[selectedAlgorithm].decisions, currentTime);
  const ahciInterval = currentInterval(data['AHCI-R'], packet?.simulation_time ?? currentTime);

  const fields = useMemo(() => packet ? [
    ['Simulation time', `${packet.simulation_time.toFixed(6)} s`],
    ['Decision point', packet.decision_point.toUpperCase()],
    ['Queue before', formatBytes(packet.queue_bytes_before)],
    ['Probability', formatProbability(packet.probability)],
    ['Random draw', packet.random_draw === null ? 'N/A' : packet.random_draw.toFixed(6)],
    ['Decision', packet.action],
  ] : [], [packet]);

  return (
    <section className="inspector-panel">
      <SectionHeader title="DECISION INSPECTOR" detail={packet ? `${selectedAlgorithm} packet event` : 'select or replay a packet'} />
      {packet ? (
        <>
          <div className="inspector-title"><strong>PACKET #{packet.packet_id}</strong><span>{packet.packet_size_bytes} bytes</span></div>
          <dl className="inspector-fields">
            {fields.map(([label, value]) => <div key={label}><dt>{label}</dt><dd>{value}</dd></div>)}
          </dl>
          {packet.algorithm === 'AHCI-R' ? (
            <div className="inspector-controller">
              <strong>CONTROLLER SNAPSHOT</strong>
              <dl>
                <div><dt>Delay risk</dt><dd>{formatProbability(ahciInterval?.delay_risk ?? null)}</dd></div>
                <div><dt>Rate risk</dt><dd>{formatProbability(ahciInterval?.rate_risk ?? null)}</dd></div>
                <div><dt>Confidence</dt><dd>{formatProbability(ahciInterval?.confidence ?? null)}</dd></div>
                <div><dt>Headroom urgency</dt><dd>{formatProbability(ahciInterval?.headroom_urgency ?? null)}</dd></div>
                <div><dt>Feed-forward</dt><dd>{formatProbability(ahciInterval?.feedforward ?? null)}</dd></div>
                <div><dt>AHCI score</dt><dd>{formatProbability(ahciInterval?.ahci_score ?? null)}</dd></div>
                <div><dt>Effective probability</dt><dd>{formatProbability(ahciInterval?.effective_probability ?? null)}</dd></div>
              </dl>
            </div>
          ) : null}
        </>
      ) : <p className="empty-state">No packet decision is available at the current playhead.</p>}
    </section>
  );
}
