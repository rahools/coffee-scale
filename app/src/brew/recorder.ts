import { BrewState, Live, Summary } from '../protocol/codec';

export interface Sample { t: number; w: number; f: number }   // ms, cg, cg/s

export interface Notes { bean?: string; grind?: string; note?: string; rating?: number }

export interface BrewRecord {
  id: string;
  startedAt: number;            // epoch ms, of the phone's clock at the first sample
  mode: number;
  curve: Sample[];
  summary?: Summary;
  notes: Notes;
  /** The app connected after the brew had started, so the first part of the curve is missing. */
  partial?: boolean;
}

export interface RecorderEvents { onRecord(r: BrewRecord): void }

const MIN_GAP_MS = 100;
const MAX_POINTS = 4000;
const PARTIAL_AFTER_MS = 1500;

/** Turns the live stream into brew records. A brew runs from the first RUNNING frame until the scale goes back to
 *  IDLE (reset); stop and resume inside it extend the same record, and each stop's summary replaces the last. */
export class BrewRecorder {
  private cur?: BrewRecord;
  private lastT = -Infinity;

  constructor(private events: RecorderEvents, private now: () => number = Date.now) {}

  get current(): BrewRecord | undefined { return this.cur; }

  push(l: Live) {
    const s = l.state;
    if (s === BrewState.Idle || s === BrewState.Armed) { this.cur = undefined; this.lastT = -Infinity; }
    else if (s === BrewState.Running && !this.cur) {
      const partial = l.elapsedMs > PARTIAL_AFTER_MS;   // the first frame we see is already well into the brew
      const startedAt = this.now() - l.elapsedMs;
      this.cur = { id: new Date(startedAt).toISOString(), startedAt, mode: l.mode, curve: [], notes: {}, ...(partial ? { partial: true } : {}) };
      this.lastT = -Infinity;
    }
    if (this.cur && s === BrewState.Running && l.elapsedMs - this.lastT >= MIN_GAP_MS && this.cur.curve.length < MAX_POINTS) {
      this.cur.curve.push({ t: l.elapsedMs, w: l.weightCg, f: l.flowCgS });
      this.lastT = l.elapsedMs;
    }
  }

  /** The scale announced a stop. Saves (or updates) the record. */
  summary(sum: Summary) {
    if (!this.cur) return;
    this.cur.summary = sum;
    this.events.onRecord(structuredClone(this.cur));
  }
}
