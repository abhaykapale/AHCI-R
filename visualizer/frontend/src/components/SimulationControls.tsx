import type { ChangeEvent } from 'react';
import { useSimulationStore, type Preset } from '../store/simulationStore';
import type { Scenario, SimulationConfig } from '../types/telemetry';
import { SectionHeader } from './common';

const presetLabels: Array<[Preset, string]> = [
  ['normal', 'NORMAL NETWORK'],
  ['burst', 'SHORT BURST'],
  ['overload', 'PERSISTENT OVERLOAD'],
  ['changing', 'CHANGING LOAD'],
];

interface NumberFieldProps {
  label: string;
  value: number;
  step?: number;
  min?: number;
  onChange: (value: number) => void;
  suffix?: string;
}

function NumberField({ label, value, step = 1, min = 0, onChange, suffix }: NumberFieldProps) {
  return (
    <label className="field-row">
      <span>{label}</span>
      <span className="field-row__input">
        <input
          type="number"
          value={value}
          step={step}
          min={min}
          onChange={(event) => onChange(Number(event.target.value))}
        />
        {suffix ? <small>{suffix}</small> : null}
      </span>
    </label>
  );
}

export function SimulationControls() {
  const config = useSimulationStore((state) => state.config);
  const setConfig = useSimulationStore((state) => state.setConfig);
  const applyPreset = useSimulationStore((state) => state.applyPreset);

  const setNumber = <K extends keyof SimulationConfig,>(key: K) => (value: number) => {
    setConfig(key, value as SimulationConfig[K]);
  };

  return (
    <aside className="configuration">
      <SectionHeader title="SIMULATION CONTROLS" detail="C++ runtime parameters" />
      <div className="preset-list">
        {presetLabels.map(([id, label]) => (
          <button type="button" key={id} onClick={() => applyPreset(id)}>{label}</button>
        ))}
      </div>
      <div className="config-form">
        <label className="field-row">
          <span>Scenario</span>
          <select
            value={config.scenario}
            onChange={(event: ChangeEvent<HTMLSelectElement>) =>
              setConfig('scenario', event.target.value as Scenario)}
          >
            <option value="steady">Steady</option>
            <option value="burst">Burst</option>
            <option value="sustained">Sustained</option>
            <option value="changing">Changing</option>
          </select>
        </label>
        <NumberField label="Duration" value={config.duration} step={0.5} min={0.05} suffix="s" onChange={setNumber('duration')} />
        <NumberField label="Bandwidth" value={config.bandwidth_mbps} step={1} min={0.01} suffix="Mbps" onChange={setNumber('bandwidth_mbps')} />
        <NumberField label="Queue size" value={config.queue_capacity_bytes} step={1200} min={1200} suffix="bytes" onChange={setNumber('queue_capacity_bytes')} />
        <NumberField label="Traffic intensity" value={config.traffic_intensity} step={0.05} min={0} suffix="× C" onChange={setNumber('traffic_intensity')} />
        <NumberField label="Packet size" value={config.packet_size_bytes} step={64} min={64} suffix="bytes" onChange={setNumber('packet_size_bytes')} />
        <NumberField label="Propagation" value={config.propagation_ms} step={1} min={0} suffix="ms" onChange={setNumber('propagation_ms')} />
        <NumberField label="Burst multiplier" value={config.burst_multiplier} step={0.1} min={0} suffix="×" onChange={setNumber('burst_multiplier')} />
        <NumberField label="Burst start" value={config.burst_start} step={0.1} min={0} suffix="s" onChange={setNumber('burst_start')} />
        <NumberField label="Burst duration" value={config.burst_duration} step={0.1} min={0} suffix="s" onChange={setNumber('burst_duration')} />
        <NumberField label="Target delay" value={config.target_delay_ms} step={1} min={0.1} suffix="ms" onChange={setNumber('target_delay_ms')} />
        <NumberField label="Severe delay" value={config.severe_delay_ms} step={1} min={0.1} suffix="ms" onChange={setNumber('severe_delay_ms')} />
        <NumberField label="Control interval" value={config.control_interval_ms} step={1} min={0.1} suffix="ms" onChange={setNumber('control_interval_ms')} />
        <NumberField label="Seed" value={config.seed} step={1} min={0} onChange={setNumber('seed')} />
        <label className="field-row field-row--checkbox">
          <span>ECN enabled</span>
          <input
            type="checkbox"
            checked={config.ecn_enabled}
            onChange={(event) => setConfig('ecn_enabled', event.target.checked)}
          />
        </label>
      </div>
      <p className="config-note">Changes take effect on the next Start. The seed controls the real C++ packet generator.</p>
    </aside>
  );
}
