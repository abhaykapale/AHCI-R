import { useSimulationStore } from './store/simulationStore';
import { usePlaybackClock } from './hooks/usePlaybackClock';
import { TopBar } from './components/TopBar';
import { SimulationControls } from './components/SimulationControls';
import { TimeScrubber } from './components/TimeScrubber';
import { NetworkDiagram } from './components/NetworkDiagram';
import { LiveMetrics } from './components/LiveMetrics';
import { AlgorithmComparison } from './components/AlgorithmComparison';
import { ComparisonCharts } from './components/ComparisonCharts';
import { AhciControlState } from './components/AhciControlState';
import { DecisionInspector } from './components/DecisionInspector';
import { EventTimeline } from './components/EventTimeline';

export default function App() {
  usePlaybackClock();
  const presentationMode = useSimulationStore((state) => state.presentationMode);
  const bridgeStatus = useSimulationStore((state) => state.bridgeStatus);
  const error = useSimulationStore((state) => state.error);
  const sessionId = useSimulationStore((state) => state.sessionId);

  return (
    <div className={`application ${presentationMode ? 'application--presentation' : ''}`}>
      <TopBar />
      <div className="workspace">
        {!presentationMode ? <SimulationControls /> : null}
        <main className="dashboard">
          <TimeScrubber />
          {bridgeStatus === 'generating' ? (
            <div className="bridge-notice">C++ simulator is generating and validating telemetry…</div>
          ) : null}
          {error ? <div className="bridge-error"><strong>SIMULATION ERROR</strong><span>{error}</span></div> : null}
          <div className="upper-grid">
            <NetworkDiagram />
            <LiveMetrics />
          </div>
          <AlgorithmComparison />
          <ComparisonCharts />
          <div className="lower-grid">
            <AhciControlState />
            <DecisionInspector />
            <EventTimeline />
          </div>
          {!presentationMode ? (
            <footer className="runtime-footer">
              <span>DATA SOURCE: C++20 SIMULATOR / JSONL PROTOCOL v1</span>
              <span>SESSION: {sessionId ?? 'NOT STARTED'}</span>
              <span>FORWARD PACKETS: DETERMINISTIC VISUAL SAMPLE · ALL NON-FORWARD EVENTS RETAINED</span>
            </footer>
          ) : null}
        </main>
      </div>
    </div>
  );
}
