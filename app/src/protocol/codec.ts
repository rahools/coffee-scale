/** TypeScript mirror of firmware/components/scale_core/src/scale_proto.c (spec: docs/protocol.md).
 *  codec.test.ts checks it against docs/protocol-vectors.json, which tools/test_proto.py checks against the C code. */

export const VERSION = 1;

const uuid = (n: number) => `c0ffee00-5ca1-4e00-a000-${n.toString(16).padStart(12, '0')}`;
export const UUID = {
  service: uuid(1),
  live: uuid(2),
  state: uuid(3),
  command: uuid(4),
  summary: uuid(5),
  batteryService: '0000180f-0000-1000-8000-00805f9b34fb',
  batteryLevel: '00002a19-0000-1000-8000-00805f9b34fb',
  decentService: '0000fff0-0000-1000-8000-00805f9b34fb',
  decentNotify: '0000fff4-0000-1000-8000-00805f9b34fb',
  decentWrite: '000036f5-0000-1000-8000-00805f9b34fb',
} as const;

export const MODES = ['Weigh', 'Pour-over', 'Espresso'] as const;
export const BREW_STATES = ['Idle', 'Armed', 'Running', 'Stopped'] as const;
export enum Mode { Weigh = 0, PourOver = 1, Espresso = 2 }
export enum BrewState { Idle = 0, Armed = 1, Running = 2, Stopped = 3 }

export const LIVE_LEN = 16;
export const STATE_LEN = 11;
export const SUMMARY_LEN = 20;

export interface Live {
  seq: number; flags: number; mode: number; state: number;
  weightCg: number; flowCgS: number; elapsedMs: number; batteryPct: number;
}
export interface DeviceState {
  version: number; mode: number; state: number; batteryPct: number; flags: number; batteryMv: number; doseCg: number;
}
export interface Summary {
  yieldCg: number; durationMs: number; doseCg: number; avgFlowCgS: number; peakFlowCgS: number; ratioX100: number; nPoints: number;
}

export const liveStable = (l: Live) => (l.flags & 1) !== 0;
export const liveUncalibrated = (l: Live) => (l.flags & 2) !== 0;
export const stateAutoStart = (s: DeviceState) => (s.flags & 1) !== 0;
export const stateUnitsOz = (s: DeviceState) => (s.flags & 2) !== 0;
export const stateUncalibrated = (s: DeviceState) => (s.flags & 4) !== 0;
export const stateBatteryLow = (s: DeviceState) => (s.flags & 8) !== 0;

const view = (b: Uint8Array) => new DataView(b.buffer, b.byteOffset, b.byteLength);

export function encodeLive(l: Live): Uint8Array {
  const b = new Uint8Array(LIVE_LEN), v = view(b);
  v.setUint8(0, l.seq); v.setUint8(1, l.flags); v.setUint8(2, l.mode); v.setUint8(3, l.state);
  v.setInt32(4, l.weightCg, true); v.setInt16(8, l.flowCgS, true); v.setUint32(10, l.elapsedMs, true);
  v.setUint8(14, l.batteryPct);
  return b;
}

export function decodeLive(b: Uint8Array): Live {
  if (b.length < LIVE_LEN) throw new Error(`live frame too short (${b.length})`);
  const v = view(b);
  return {
    seq: v.getUint8(0), flags: v.getUint8(1), mode: v.getUint8(2), state: v.getUint8(3),
    weightCg: v.getInt32(4, true), flowCgS: v.getInt16(8, true), elapsedMs: v.getUint32(10, true), batteryPct: v.getUint8(14),
  };
}

export function encodeState(s: DeviceState): Uint8Array {
  const b = new Uint8Array(STATE_LEN), v = view(b);
  v.setUint8(0, s.version); v.setUint8(1, s.mode); v.setUint8(2, s.state); v.setUint8(3, s.batteryPct); v.setUint8(4, s.flags);
  v.setUint16(5, s.batteryMv, true); v.setInt32(7, s.doseCg, true);
  return b;
}

export function decodeState(b: Uint8Array): DeviceState {
  if (b.length < STATE_LEN) throw new Error(`state frame too short (${b.length})`);
  const v = view(b);
  return {
    version: v.getUint8(0), mode: v.getUint8(1), state: v.getUint8(2), batteryPct: v.getUint8(3), flags: v.getUint8(4),
    batteryMv: v.getUint16(5, true), doseCg: v.getInt32(7, true),
  };
}

export function encodeSummary(s: Summary): Uint8Array {
  const b = new Uint8Array(SUMMARY_LEN), v = view(b);
  v.setInt32(0, s.yieldCg, true); v.setUint32(4, s.durationMs, true); v.setInt32(8, s.doseCg, true);
  v.setInt16(12, s.avgFlowCgS, true); v.setInt16(14, s.peakFlowCgS, true); v.setInt16(16, s.ratioX100, true); v.setUint16(18, s.nPoints, true);
  return b;
}

export function decodeSummary(b: Uint8Array): Summary {
  if (b.length < SUMMARY_LEN) throw new Error(`summary frame too short (${b.length})`);
  const v = view(b);
  return {
    yieldCg: v.getInt32(0, true), durationMs: v.getUint32(4, true), doseCg: v.getInt32(8, true),
    avgFlowCgS: v.getInt16(12, true), peakFlowCgS: v.getInt16(14, true), ratioX100: v.getInt16(16, true), nPoints: v.getUint16(18, true),
  };
}

// ---- commands ----
export type Command =
  | { op: 'tare' } | { op: 'start' } | { op: 'stop' } | { op: 'reset' }
  | { op: 'mode'; mode: Mode } | { op: 'autoStart'; on: boolean };

export function encodeCommand(c: Command): Uint8Array {
  switch (c.op) {
    case 'tare': return Uint8Array.of(1);
    case 'start': return Uint8Array.of(2);
    case 'stop': return Uint8Array.of(3);
    case 'reset': return Uint8Array.of(4);
    case 'mode': return Uint8Array.of(5, c.mode);
    case 'autoStart': return Uint8Array.of(6, c.on ? 1 : 0);
  }
}

/** Parse as the firmware does (for the mock scale): null = rejected (wrong length, unknown op or bad argument). */
export function parseCommand(b: Uint8Array): Command | null {
  if (b.length < 1) return null;
  switch (b[0]) {
    case 1: return b.length === 1 ? { op: 'tare' } : null;
    case 2: return b.length === 1 ? { op: 'start' } : null;
    case 3: return b.length === 1 ? { op: 'stop' } : null;
    case 4: return b.length === 1 ? { op: 'reset' } : null;
    case 5: return b.length === 2 && b[1] <= 2 ? { op: 'mode', mode: b[1] } : null;
    case 6: return b.length === 2 && b[1] <= 1 ? { op: 'autoStart', on: b[1] === 1 } : null;
    default: return null;
  }
}

// ---- Decent (used by the mock; the app itself speaks the custom service) ----
export const decentXor = (b: Uint8Array, n = b.length) => b.slice(0, n).reduce((x, y) => x ^ y, 0);

export function decentWeight(weightCg: number, stable: boolean): Uint8Array {
  const dg = weightCg >= 0 ? Math.floor((weightCg + 5) / 10) : -Math.floor((-weightCg + 5) / 10);
  const sat = Math.max(-32768, Math.min(32767, dg));
  const b = new Uint8Array(7), v = view(b);
  b[0] = 0x03; b[1] = stable ? 0xce : 0xca; v.setInt16(2, sat, false);
  b[6] = decentXor(b, 6);
  return b;
}

// ---- helpers ----
export const toHex = (b: Uint8Array) => Array.from(b, (x) => x.toString(16).padStart(2, '0')).join('');
export const fromHex = (h: string) => Uint8Array.from(h.match(/../g) ?? [], (x) => parseInt(x, 16));

/** Grams from centigrams. */
export const grams = (cg: number) => cg / 100;
