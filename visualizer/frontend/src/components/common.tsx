import type { ReactNode } from 'react';

export function SectionHeader({ title, detail }: { title: string; detail?: string }): ReactNode {
  return (
    <header className="section-header">
      <h2>{title}</h2>
      {detail ? <span>{detail}</span> : null}
    </header>
  );
}

export function Metric({ label, value, tone = 'default' }: {
  label: string;
  value: string;
  tone?: 'default' | 'signal' | 'warning' | 'danger';
}): ReactNode {
  return (
    <div className={`metric metric--${tone}`}>
      <span className="metric__label">{label}</span>
      <span className="metric__value">{value}</span>
    </div>
  );
}

export function StateText({ value }: { value: string | null }): ReactNode {
  const normalized = value ?? 'N/A';
  return <span className={`state-text state-text--${normalized.toLowerCase()}`}>{normalized}</span>;
}
