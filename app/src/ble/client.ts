import {
  Command, DeviceState, Live, Summary, decodeLive, decodeState, decodeSummary, encodeCommand, VERSION,
} from '../protocol/codec';
import { Link, ScaleDevice, Transport } from './transport';

export type Status = 'idle' | 'scanning' | 'connecting' | 'connected' | 'reconnecting';

export interface ClientSnapshot {
  status: Status;
  devices: ScaleDevice[];
  device?: ScaleDevice;
  live?: Live;
  state?: DeviceState;
  summary?: Summary;
  error?: string;
  /** Firmware speaks a newer protocol than this app. */
  versionMismatch: boolean;
}

export interface ClientHooks {
  onLive?(l: Live): void;
  onSummary?(s: Summary): void;
  onConnected?(d: ScaleDevice): void;
}

export interface Timers {
  setTimeout(fn: () => void, ms: number): unknown;
  clearTimeout(h: unknown): void;
  now(): number;
}
const realTimers: Timers = { setTimeout: (f, m) => setTimeout(f, m), clearTimeout: (h) => clearTimeout(h as never), now: () => Date.now() };

export const RECONNECT_DELAYS_MS = [1000, 2000, 4000, 8000, 15000];
/** Live frames come at least once a second, so this long without one means the link is dead. */
export const STALE_AFTER_MS = 5000;

/** Scan, connect, keep connected. Single link; the phone is one of up to three centrals the scale supports. */
export class ScaleClient {
  private snap: ClientSnapshot = { status: 'idle', devices: [], versionMismatch: false };
  private listeners = new Set<() => void>();
  private stopScan?: () => void;
  private link?: Link;
  private target?: ScaleDevice;
  private wanted = false;
  private attempt = 0;
  private retryTimer?: unknown;
  private watchdog?: unknown;
  private lastFrameAt = 0;
  private generation = 0;   // invalidates callbacks from a link we already gave up on

  constructor(private transport: Transport, private hooks: ClientHooks = {}, private timers: Timers = realTimers) {}

  getSnapshot = (): ClientSnapshot => this.snap;
  subscribe = (fn: () => void) => { this.listeners.add(fn); return () => { this.listeners.delete(fn); }; };

  private set(p: Partial<ClientSnapshot>) {
    this.snap = { ...this.snap, ...p };
    this.listeners.forEach((f) => f());
  }

  startScan() {
    if (this.stopScan) return;
    this.set({ status: this.snap.status === 'idle' ? 'scanning' : this.snap.status, devices: [], error: undefined });
    this.stopScan = this.transport.scan(
      (d) => {
        const rest = this.snap.devices.filter((x) => x.id !== d.id);
        this.set({ devices: [...rest, d].sort((a, b) => (b.rssi ?? -999) - (a.rssi ?? -999)) });
      },
      (m) => { this.stopScanning(); this.set({ error: m }); },
    );
  }

  stopScanning() {
    this.stopScan?.();
    this.stopScan = undefined;
    if (this.snap.status === 'scanning') this.set({ status: 'idle' });
  }

  async connect(device: ScaleDevice) {
    this.stopScanning();
    this.wanted = true;
    this.target = device;
    this.attempt = 0;
    await this.open(false);
  }

  async disconnect() {
    this.wanted = false;
    this.generation++;
    this.timers.clearTimeout(this.retryTimer);
    this.timers.clearTimeout(this.watchdog);
    const l = this.link;
    this.link = undefined;
    this.set({ status: 'idle', live: undefined });
    try { await l?.disconnect(); } catch { /* already gone */ }
  }

  async send(c: Command) {
    if (!this.link) throw new Error('not connected');
    await this.link.write(encodeCommand(c));
  }

  private async open(isRetry: boolean) {
    const device = this.target;
    if (!device || !this.wanted) return;
    const gen = ++this.generation;
    this.set({ status: isRetry ? 'reconnecting' : 'connecting', device, error: undefined });
    try {
      const link = await this.transport.connect(device.id, {
        onLive: (f) => { if (gen === this.generation) this.gotLive(f); },
        onState: (f) => { if (gen === this.generation) this.safe(() => this.set({ state: decodeState(f) })); },
        onSummary: (f) => {
          if (gen !== this.generation) return;
          this.safe(() => { const s = decodeSummary(f); this.set({ summary: s }); this.hooks.onSummary?.(s); });
        },
        onDisconnect: (e) => { if (gen === this.generation) this.lost(e); },
      });
      if (gen !== this.generation) { void link.disconnect().catch(() => {}); return; }   // cancelled while connecting
      this.link = link;
      this.attempt = 0;
      this.lastFrameAt = this.timers.now();
      const st = decodeState(await link.readState());
      this.set({ status: 'connected', state: st, versionMismatch: st.version > VERSION });
      this.armWatchdog(gen);
      this.hooks.onConnected?.(device);
    } catch (e) {
      if (gen !== this.generation) return;
      this.lost(e instanceof Error ? e.message : String(e));
    }
  }

  private safe(fn: () => void) {
    try { fn(); } catch (e) { this.set({ error: `bad frame from scale: ${e instanceof Error ? e.message : e}` }); }
  }

  private gotLive(f: Uint8Array) {
    this.lastFrameAt = this.timers.now();
    this.safe(() => {
      const l = decodeLive(f);
      this.set({ live: l });
      this.hooks.onLive?.(l);
    });
  }

  private armWatchdog(gen: number) {
    this.timers.clearTimeout(this.watchdog);
    this.watchdog = this.timers.setTimeout(() => {
      if (gen !== this.generation || !this.link) return;
      if (this.timers.now() - this.lastFrameAt > STALE_AFTER_MS) { void this.link.disconnect().catch(() => {}); this.lost('no data from the scale'); }
      else this.armWatchdog(gen);
    }, 1000);
  }

  /** Link dropped or never came up: try again with backoff while the user wants a connection. */
  private lost(error?: string) {
    this.link = undefined;
    this.generation++;
    this.timers.clearTimeout(this.watchdog);
    if (!this.wanted) return;
    const delay = RECONNECT_DELAYS_MS[Math.min(this.attempt++, RECONNECT_DELAYS_MS.length - 1)];
    this.set({ status: 'reconnecting', error });
    this.timers.clearTimeout(this.retryTimer);
    this.retryTimer = this.timers.setTimeout(() => { void this.open(true); }, delay);
  }
}
