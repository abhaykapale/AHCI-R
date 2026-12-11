import { create } from 'zustand';
import { connectTelemetry, createSimulation } from '../services/api';
import {
  ALGORITHMS,
  type Algorithm,
  type AlgorithmData,
  type BridgeStatus,
  type PacketDecisionEvent,
  type RunState,
  type SimulationConfig,
  type TelemetryEvent,
} from '../types/telemetry';

const emptyAlgorithmData = (): AlgorithmData => ({
  start: null,
  intervals: [],
  decisions: [],
  end: null,
});

const emptyData = (): Record<Algorithm, AlgorithmData> => ({
  'AHCI-R': emptyAlgorithmData(),
  RED: emptyAlgorithmData(),
  CoDel: emptyAlgorithmData(),
  PIE: emptyAlgorithmData(),
});

export const defaultConfig: SimulationConfig = {
  scenario: 'burst',
  algorithms: [...ALGORITHMS],
  duration: 6,
  queue_capacity_bytes: 256_000,
  bandwidth_mbps: 10,
  propagation_ms: 20,
  traffic_intensity: 0.75,
  packet_size_bytes: 1200,
  burst_multiplier: 2,
  burst_start: 2,
  burst_duration: 1,
  target_delay_ms: 15,
  severe_delay_ms: 30,
  control_interval_ms: 5,
  ecn_enabled: false,
  seed: 42,
};

export type Preset = 'normal' | 'burst' | 'overload' | 'changing';

const presets: Record<Preset, Partial<SimulationConfig>> = {
  normal: { scenario: 'steady', traffic_intensity: 0.65, duration: 6 },
  burst: {
    scenario: 'burst', traffic_intensity: 0.75, burst_multiplier: 2,
    burst_start: 2, burst_duration: 1, duration: 6,
  },
  overload: { scenario: 'sustained', traffic_intensity: 0.95, burst_multiplier: 1.5, duration: 6 },
  changing: { scenario: 'changing', traffic_intensity: 0.85, duration: 8 },
};

interface SimulationState {
  config: SimulationConfig;
  bridgeStatus: BridgeStatus;
  sessionId: string | null;
  error: string | null;
  data: Record<Algorithm, AlgorithmData>;
  currentTime: number;
  speed: number;
  playing: boolean;
  selectedAlgorithm: Algorithm;
  selectedPacket: PacketDecisionEvent | null;
  visibleAlgorithms: Record<Algorithm, boolean>;
  presentationMode: boolean;
  setConfig: <K extends keyof SimulationConfig>(key: K, value: SimulationConfig[K]) => void;
  applyPreset: (preset: Preset) => void;
  startSimulation: () => Promise<void>;
  ingest: (events: TelemetryEvent[]) => void;
  setBridgeStatus: (status: BridgeStatus, error: string | null) => void;
  pause: () => void;
  resume: () => void;
  resetReplay: () => void;
  seek: (time: number) => void;
  advance: (elapsedRealSeconds: number) => void;
  setSpeed: (speed: number) => void;
  setSelectedAlgorithm: (algorithm: Algorithm) => void;
  setSelectedPacket: (packet: PacketDecisionEvent | null) => void;
  toggleAlgorithm: (algorithm: Algorithm) => void;
  togglePresentationMode: () => void;
  runState: () => RunState;
}

let disconnectStream: (() => void) | null = null;

export const useSimulationStore = create<SimulationState>((set, get) => ({
  config: defaultConfig,
  bridgeStatus: 'idle',
  sessionId: null,
  error: null,
  data: emptyData(),
  currentTime: 0,
  speed: 1,
  playing: false,
  selectedAlgorithm: 'AHCI-R',
  selectedPacket: null,
  visibleAlgorithms: { 'AHCI-R': true, RED: true, CoDel: true, PIE: true },
  presentationMode: false,

  setConfig: (key, value) => set((state) => ({ config: { ...state.config, [key]: value } })),
  applyPreset: (preset) => set((state) => ({
    config: { ...state.config, ...presets[preset] },
    currentTime: 0,
    playing: false,
  })),
  startSimulation: async () => {
    disconnectStream?.();
    disconnectStream = null;
    set({
      bridgeStatus: 'generating', sessionId: null, error: null,
      data: emptyData(), currentTime: 0, playing: false, selectedPacket: null,
    });
    try {
      const session = await createSimulation(get().config);
      set({ sessionId: session.id });
      disconnectStream = connectTelemetry(
        session.id,
        (events) => get().ingest(events),
        (status, error) => get().setBridgeStatus(status, error),
      );
    } catch (error) {
      set({ bridgeStatus: 'error', error: error instanceof Error ? error.message : String(error) });
    }
  },
  ingest: (events) => set((state) => {
    const next = { ...state.data };
    const copied = new Set<Algorithm>();
    for (const event of events) {
      if (!copied.has(event.algorithm)) {
        const current = next[event.algorithm];
        next[event.algorithm] = {
          ...current,
          intervals: [...current.intervals],
          decisions: [...current.decisions],
        };
        copied.add(event.algorithm);
      }
      const current = next[event.algorithm];
      if (event.event_type === 'simulation_start') current.start = event;
      else if (event.event_type === 'interval_update') current.intervals.push(event);
      else if (event.event_type === 'packet_decision') current.decisions.push(event);
      else current.end = event;
    }
    return { data: next };
  }),
  setBridgeStatus: (status, error) => set((state) => ({
    bridgeStatus: status,
    error,
    playing: status === 'ready' ? true : state.playing,
    currentTime: status === 'ready' ? 0 : state.currentTime,
  })),
  pause: () => set({ playing: false }),
  resume: () => set((state) => ({
    playing: state.bridgeStatus === 'ready' && state.currentTime < state.config.duration,
  })),
  resetReplay: () => set({ currentTime: 0, playing: false, selectedPacket: null }),
  seek: (time) => set((state) => ({
    currentTime: Math.min(state.config.duration, Math.max(0, time)),
    selectedPacket: null,
  })),
  advance: (elapsedRealSeconds) => set((state) => {
    if (!state.playing || state.bridgeStatus !== 'ready') return state;
    const next = Math.min(state.config.duration, state.currentTime + elapsedRealSeconds * state.speed);
    return { currentTime: next, playing: next < state.config.duration };
  }),
  setSpeed: (speed) => set({ speed }),
  setSelectedAlgorithm: (selectedAlgorithm) => set({ selectedAlgorithm, selectedPacket: null }),
  setSelectedPacket: (selectedPacket) => set({ selectedPacket }),
  toggleAlgorithm: (algorithm) => set((state) => ({
    visibleAlgorithms: {
      ...state.visibleAlgorithms,
      [algorithm]: !state.visibleAlgorithms[algorithm],
    },
  })),
  togglePresentationMode: () => set((state) => ({ presentationMode: !state.presentationMode })),
  runState: () => {
    const state = get();
    if (state.bridgeStatus === 'error') return 'ERROR';
    if (state.bridgeStatus === 'generating') return 'GENERATING';
    if (state.bridgeStatus === 'idle') return 'IDLE';
    if (state.playing) return 'RUNNING';
    if (state.currentTime >= state.config.duration) return 'COMPLETE';
    return 'PAUSED';
  },
}));
