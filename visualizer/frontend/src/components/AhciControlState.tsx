import { motion } from 'framer-motion';
import { useSimulationStore } from '../store/simulationStore';
import { currentInterval, formatBytes, formatDelay, formatProbability, formatRate } from '../utils/telemetry';
import { SectionHeader, StateText } from './common';

interface Stage {
  label: string;
  value: string;
  raw: number | null;
}

export function AhciControlState() {
  const currentTime = useSimulationStore((state) => state.currentTime);
  const data = useSimulationStore((state) => state.data['AHCI-R']);
  const interval = currentInterval(data, currentTime);

  const stages: Stage[] = [
    { label: 'FILTERED SOJOURN', value: formatDelay(interval?.filtered_sojourn ?? null), raw: interval?.filtered_sojourn ?? null },
    { label: 'DELAY RISK', value: formatProbability(interval?.delay_risk ?? null), raw: interval?.delay_risk ?? null },
    { label: 'RATE DEFICIT', value: formatRate(interval?.rate_deficit ?? null), raw: interval?.rate_deficit ?? null },
    { label: 'RATE RISK', value: formatProbability(interval?.rate_risk ?? null), raw: interval?.rate_risk ?? null },
    { label: 'REMAINING BUFFER', value: formatBytes(interval?.remaining_buffer_bytes ?? null), raw: interval?.remaining_buffer_bytes ?? null },
    { label: 'TIME-TO-FILL', value: !interval ? 'N/A' : interval.time_to_fill === null ? '∞' : `${(interval.time_to_fill * 1000).toFixed(2)} ms`, raw: interval?.time_to_fill ?? null },
    { label: 'HEADROOM URGENCY', value: formatProbability(interval?.headroom_urgency ?? null), raw: interval?.headroom_urgency ?? null },
    { label: 'CONFIDENCE', value: formatProbability(interval?.confidence ?? null), raw: interval?.confidence ?? null },
    { label: 'FEED-FORWARD', value: formatProbability(interval?.feedforward ?? null), raw: interval?.feedforward ?? null },
    { label: 'AHCI SCORE', value: formatProbability(interval?.ahci_score ?? null), raw: interval?.ahci_score ?? null },
    { label: 'CONTROLLER PROB.', value: formatProbability(interval?.controller_probability ?? null), raw: interval?.controller_probability ?? null },
    { label: 'EFFECTIVE PROB.', value: formatProbability(interval?.effective_probability ?? null), raw: interval?.effective_probability ?? null },
  ];

  const explanations: string[] = [];
  if (!interval) explanations.push('Awaiting AHCI-R interval telemetry.');
  else {
    if ((interval.rate_deficit ?? 0) > 0) explanations.push('Arrival rate exceeds service rate.');
    else explanations.push('Service rate currently meets or exceeds arrival rate.');
    if ((interval.headroom_urgency ?? 0) > 0.5) explanations.push('Predicted remaining buffer headroom is becoming urgent.');
    if ((interval.confidence ?? 0) < (interval.confidence_target ?? 0) - 0.05) explanations.push('Slew limiting is constraining feed-forward authority.');
    if ((interval.feedforward ?? 0) < 0.05 && (interval.rate_risk ?? 0) > 0) explanations.push('Confidence or headroom gating limits rate-deficit evidence.');
    if (interval.work_conserving_guard) explanations.push('Small-queue guard suppresses the effective probability.');
    if (interval.hard_safety) explanations.push('Hard queue safety is latched.');
  }

  return (
    <section className="ahci-panel">
      <SectionHeader title="AHCI CONTROL STATE" detail="actual AHCIEngine interval values" />
      <div className="ahci-state-line">
        <span>Controller state</span><StateText value={interval?.state ?? null} />
        <span>Offered</span><strong>{formatRate(interval?.filtered_arrival_rate ?? null)}</strong>
        <span>Service</span><strong>{formatRate(interval?.filtered_service_rate ?? null)}</strong>
      </div>
      <div className="pipeline">
        {stages.map((stage, index) => (
          <div className="pipeline__group" key={stage.label}>
            <motion.div
              className="pipeline__stage"
              key={`${stage.label}:${stage.value}`}
              initial={{ backgroundColor: '#e5eef0' }}
              animate={{ backgroundColor: '#ffffff' }}
              transition={{ duration: 0.35 }}
            >
              <span>{stage.label}</span>
              <strong>{stage.value}</strong>
              {stage.raw !== null && stage.raw >= 0 && stage.raw <= 1
                ? <i><b style={{ width: `${Math.min(100, stage.raw * 100)}%` }} /></i>
                : null}
            </motion.div>
            {index < stages.length - 1 ? <span className="pipeline__arrow">→</span> : null}
          </div>
        ))}
      </div>
      <div className="decision-context">
        <strong>DECISION CONTEXT</strong>
        {explanations.map((explanation) => <span key={explanation}>{explanation}</span>)}
      </div>
    </section>
  );
}
