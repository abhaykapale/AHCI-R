import { useEffect, useMemo, useRef } from 'react';
import { useSimulationStore } from '../store/simulationStore';
import { currentInterval, formatBytes, formatPercent, formatRate, serviceRate } from '../utils/telemetry';
import { SectionHeader } from './common';

const colors = {
  forward: '#087f8c',
  drop: '#b43a3a',
  mark: '#b56613',
  overflow: '#762c2c',
  line: '#8896a3',
  node: '#26313b',
};

export function NetworkDiagram() {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const currentTime = useSimulationStore((state) => state.currentTime);
  const selectedAlgorithm = useSimulationStore((state) => state.selectedAlgorithm);
  const presentationMode = useSimulationStore((state) => state.presentationMode);
  const data = useSimulationStore((state) => state.data[selectedAlgorithm]);
  const interval = currentInterval(data, currentTime);
  const start = data.start;
  const recentPackets = useMemo(() => data.decisions.filter((event) => (
    event.simulation_time <= currentTime && event.simulation_time >= currentTime - 0.55
  )).slice(-180), [currentTime, data.decisions]);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const parent = canvas.parentElement;
    if (!parent) return;
    const ratio = window.devicePixelRatio || 1;
    const width = Math.max(700, parent.clientWidth);
    const height = 205;
    canvas.width = width * ratio;
    canvas.height = height * ratio;
    canvas.style.width = `${width}px`;
    canvas.style.height = `${height}px`;
    const context = canvas.getContext('2d');
    if (!context) return;
    context.scale(ratio, ratio);
    context.clearRect(0, 0, width, height);

    const margin = 70;
    const y = 87;
    const positions = [margin, width * 0.28, width * 0.5, width * 0.72, width - margin];
    const labels = ['SOURCE', 'ROUTER', 'QUEUE', 'LINK', 'DESTINATION'];
    context.strokeStyle = colors.line;
    context.lineWidth = 1;
    context.beginPath();
    context.moveTo(positions[0] ?? 0, y);
    context.lineTo(positions[4] ?? width, y);
    context.stroke();

    positions.forEach((x, index) => {
      const isQueue = index === 2;
      context.fillStyle = isQueue ? '#eef2f4' : '#ffffff';
      context.strokeStyle = isQueue ? '#087f8c' : '#62717f';
      context.lineWidth = isQueue ? 2 : 1;
      context.fillRect(x - 42, y - 28, 84, 56);
      context.strokeRect(x - 42, y - 28, 84, 56);
      context.fillStyle = colors.node;
      context.font = '600 11px Segoe UI, Arial';
      context.textAlign = 'center';
      context.fillText(labels[index] ?? '', x, y + 4);
    });

    const fraction = Math.max(0, Math.min(1, interval?.queue_fraction ?? 0));
    const queueX = positions[2] ?? width / 2;
    context.fillStyle = fraction >= 0.9 ? '#b43a3a' : fraction >= 0.65 ? '#b56613' : '#087f8c';
    context.globalAlpha = 0.28;
    context.fillRect(queueX - 40, y + 26 - 52 * fraction, 80, 52 * fraction);
    context.globalAlpha = 1;

    for (const packet of recentPackets) {
      const age = currentTime - packet.simulation_time;
      const progress = Math.min(1, Math.max(0, age / 0.45));
      let x: number;
      let packetY = y;
      if (packet.action === 'DROP_AQM' || packet.action === 'DROP_OVERFLOW') {
        if (progress < 0.42) {
          x = (positions[0] ?? 0) + ((positions[1] ?? 0) - (positions[0] ?? 0)) * progress / 0.42;
        } else {
          x = positions[1] ?? 0;
          packetY = y + (progress - 0.42) * 120;
        }
      } else {
        x = (positions[0] ?? 0) + ((positions[4] ?? width) - (positions[0] ?? 0)) * progress;
      }
      const lane = ((packet.packet_id % 5) - 2) * 4;
      packetY += lane;
      context.fillStyle = packet.action === 'MARK_ECN'
        ? colors.mark
        : packet.action === 'DROP_OVERFLOW'
          ? colors.overflow
          : packet.action === 'DROP_AQM' ? colors.drop : colors.forward;
      context.fillRect(x - 3, packetY - 2, 7, 4);
    }

    context.textAlign = 'center';
    context.font = '10px Cascadia Mono, Consolas, monospace';
    context.fillStyle = '#62717f';
    context.fillText('offered packets', (positions[0] ?? 0), 135);
    context.fillText('AQM decision', (positions[1] ?? 0), 135);
    context.fillText('finite FIFO', queueX, 135);
    context.fillText('service', (positions[3] ?? 0), 135);

    context.textAlign = 'left';
    context.fillStyle = '#62717f';
    context.fillText('FORWARD', margin, 179);
    context.fillStyle = colors.forward;
    context.fillRect(margin - 14, 175, 8, 4);
    context.fillStyle = '#62717f';
    context.fillText('AQM DROP', margin + 95, 179);
    context.fillStyle = colors.drop;
    context.fillRect(margin + 80, 175, 8, 4);
    context.fillStyle = '#62717f';
    context.fillText('ECN MARK', margin + 200, 179);
    context.fillStyle = colors.mark;
    context.fillRect(margin + 185, 175, 8, 4);
  }, [currentTime, interval?.queue_fraction, presentationMode, recentPackets]);

  const rate = serviceRate(interval);
  const capacity = start?.link_bandwidth_bytes_per_second ?? null;
  const utilization = rate !== null && capacity ? Math.min(1, rate / capacity) : null;

  return (
    <section className="network-panel">
      <SectionHeader title="NETWORK SIMULATION" detail={`${selectedAlgorithm} · real packet decisions`} />
      <div className="network-canvas-wrap"><canvas ref={canvasRef} /></div>
      <div className="network-readout">
        <div>
          <span>QUEUE</span>
          <strong>{formatBytes(interval?.queue_bytes ?? null)} / {formatBytes(start?.queue_capacity_bytes ?? null)}</strong>
          <small>{interval?.queue_packets ?? 0} packets · {formatPercent(interval?.queue_fraction ?? null)}</small>
          <div className="queue-track"><i style={{ width: `${Math.min(100, (interval?.queue_fraction ?? 0) * 100)}%` }} /></div>
        </div>
        <div>
          <span>LINK</span>
          <strong>{formatRate(rate)} / {start ? `${(start.link_bandwidth_bytes_per_second * 8 / 1_000_000).toFixed(1)} Mbps` : 'N/A'}</strong>
          <small>{formatPercent(utilization)} interval utilization</small>
          <div className="link-activity"><i style={{ width: `${Math.min(100, (utilization ?? 0) * 100)}%` }} /></div>
        </div>
      </div>
    </section>
  );
}
