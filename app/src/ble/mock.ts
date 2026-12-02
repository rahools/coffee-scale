import {
  BrewState, Command, DeviceState, Live, Mode, Summary, decentWeight, encodeLive, encodeState, encodeSummary, parseCommand, VERSION,
} from '../protocol/codec';
import { Link, LinkHandlers, ScaleDevice, Transport } from './transport';

export interface Clock {
  setInterval(fn: () => void, ms: number): unknown;
  clearInterval(h: unknown): void;
}
const realClock: Clock = { setInterval: (f, m) => setInterval(f, m), clearInterval: (h) => clearInterval(h as never) };

const TICK_MS = 100;

/** A software scale that speaks the real protocol (frames are built with the same codec the app decodes with),
 *  so the app can be developed and demoed without the board. While the timer runs it pours a plausible brew. */
export class MockScale {
  mode: Mode = Mode.PourOver;
  state: BrewState = BrewState.Idle;
  autoStart = true;
  private net = 0;            // cg
  private raw = 0;            // cg on the platform (net + tare)
  private tareCg = 0;
  private elapsed = 0;        // ms
  private prevNet = 0;
  private flow = 0;           // cg/s
  private peak = 0;
  private doseCg = 0;
  private seq = 0;
  private sumFlow = 0;
  private sumN = 0;
  private lastSummary?: Summary;

  constructor(private emit: { live(b: Uint8Array): void; state(b: Uint8Array): void; summary(b: Uint8Array): void }) {
    this.raw = 0;
    this.tareCg = 0;
  }

  /** Total to pour for the current mode, cg, and the pace profile (cg/s) at a given brew time. */
  private target() { return this.mode === Mode.Espresso ? 3600 : 30000; }
  private profile(tMs: number): number {
    const t = tMs / 1000;
    if (this.mode === Mode.Espresso) return t < 6 ? 0 : t < 30 ? 150 : 0;           // ~1.5 g/s for 24 s
    if (t < 3) return 0;                       // dry
    if (t < 13) return 500;                    // bloom: 50 g
    if (t < 40) return 0;                      // wait
    if (t < 125) return 270;                   // main pour
    return 0;
  }

  apply(c: Command) {
    switch (c.op) {
      case 'tare': this.tareCg = this.raw; this.net = 0; break;
      case 'start':
        if (this.mode === Mode.Weigh) this.mode = Mode.PourOver;
        if (this.state === BrewState.Idle) { this.dose(); this.tareCg = this.raw; this.net = 0; this.state = BrewState.Running; }
        else if (this.state !== BrewState.Running) this.state = BrewState.Running;
        break;
      case 'stop':
        if (this.state === BrewState.Running) { this.state = BrewState.Stopped; this.finish(); }
        break;
      case 'reset': this.reset(); break;
      case 'mode': this.mode = c.mode; this.reset(); break;
      case 'autoStart': this.autoStart = c.on; break;
    }
    this.emit.state(this.stateFrame());
  }

  private dose() { this.doseCg = this.mode === Mode.Espresso ? 1800 : 0; }

  private reset() {
    this.state = BrewState.Idle; this.elapsed = 0; this.raw = 0; this.tareCg = 0; this.net = 0; this.flow = 0;
    this.peak = 0; this.sumFlow = 0; this.sumN = 0; this.doseCg = 0; this.prevNet = 0;
  }

  private finish() {
    const s: Summary = {
      yieldCg: this.net, durationMs: this.elapsed, doseCg: this.doseCg, avgFlowCgS: this.sumN ? Math.round(this.sumFlow / this.sumN) : 0,
      peakFlowCgS: this.peak, ratioX100: this.doseCg > 0 ? Math.round((this.net * 100) / this.doseCg) : 0, nPoints: Math.min(1200, Math.round(this.elapsed / 250)),
    };
    this.lastSummary = s;
    this.emit.summary(encodeSummary(s));
  }

  lastSummaryValue() { return this.lastSummary; }

  stateFrame(): Uint8Array {
    const st: DeviceState = {
      version: VERSION, mode: this.mode, state: this.state, batteryPct: 87, flags: this.autoStart ? 1 : 0, batteryMv: 3950, doseCg: this.doseCg,
    };
    return encodeState(st);
  }

  private live(): Live {
    return {
      seq: this.seq++ & 0xff, flags: Math.abs(this.flow) < 20 ? 1 : 0, mode: this.mode, state: this.state,
      weightCg: this.net, flowCgS: Math.round(this.flow), elapsedMs: this.elapsed, batteryPct: 87,
    };
  }

  /** One 100 ms step. Returns the Decent frame too, for tests of that service. */
  tick() {
    if (this.state === BrewState.Running) {
      this.elapsed += TICK_MS;
      const want = Math.min(this.profile(this.elapsed), Math.max(0, this.target() - this.net) * 10);
      this.net += Math.round((want * TICK_MS) / 1000 + (Math.random() - 0.5) * 2);
      this.raw = this.tareCg + this.net;
      this.flow = ((this.net - this.prevNet) * 1000) / TICK_MS;
      this.prevNet = this.net;
      this.peak = Math.max(this.peak, Math.round(this.flow));
      if (this.flow > 20) { this.sumFlow += this.flow; this.sumN++; }
      if (this.autoStart && this.elapsed > 150000) { this.state = BrewState.Stopped; this.finish(); }
    } else this.flow = 0;
    this.emit.live(encodeLive(this.live()));
    return decentWeight(this.net, Math.abs(this.flow) < 20);
  }
}

/** Fake radio with one scale in range. */
export class MockTransport implements Transport {
  readonly scale: MockScale;
  private handlers?: LinkHandlers;
  private timer?: unknown;
  connectDelayMs = 300;

  constructor(private clock: Clock = realClock, private wait: (ms: number) => Promise<void> = (ms) => new Promise((r) => setTimeout(r, ms))) {
    this.scale = new MockScale({
      live: (b) => this.handlers?.onLive(b), state: (b) => this.handlers?.onState(b), summary: (b) => this.handlers?.onSummary(b),
    });
  }

  scan(onDevice: (d: ScaleDevice) => void) {
    const t = setTimeout(() => onDevice({ id: 'mock-0', name: 'Demo scale', rssi: -48 }), 200);
    return () => clearTimeout(t);
  }

  async connect(_id: string, h: LinkHandlers): Promise<Link> {
    await this.wait(this.connectDelayMs);
    this.handlers = h;
    this.timer = this.clock.setInterval(() => this.scale.tick(), TICK_MS);
    const stop = () => { this.clock.clearInterval(this.timer); this.handlers = undefined; };
    return {
      write: async (b) => {
        const c = parseCommand(b);
        if (!c) throw new Error('ATT error 0x82 (command rejected)');
        this.scale.apply(c);
      },
      readState: async () => this.scale.stateFrame(),
      disconnect: async () => stop(),
    };
  }

  /** Simulate the scale walking out of range. */
  dropLink() {
    const h = this.handlers;
    this.clock.clearInterval(this.timer);
    this.handlers = undefined;
    h?.onDisconnect('link lost');
  }
}

