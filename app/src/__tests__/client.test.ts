import { RECONNECT_DELAYS_MS, STALE_AFTER_MS, ScaleClient, Timers } from '../ble/client';
import { Link, LinkHandlers, ScaleDevice, Transport } from '../ble/transport';
import { BrewState, Live, encodeLive, encodeState, encodeSummary, VERSION } from '../protocol/codec';

/** Manual clock + scriptable radio. */
class FakeTimers implements Timers {
  t = 0; private q: { at: number; fn: () => void; id: number }[] = []; private n = 0;
  setTimeout(fn: () => void, ms: number) { const id = ++this.n; this.q.push({ at: this.t + ms, fn, id }); return id; }
  clearTimeout(h: unknown) { this.q = this.q.filter((x) => x.id !== h); }
  now() { return this.t; }
  async advance(ms: number) {
    const end = this.t + ms;
    for (;;) {
      this.q.sort((a, b) => a.at - b.at);
      const next = this.q[0];
      if (!next || next.at > end) break;
      this.q.shift(); this.t = next.at; next.fn();
      await flush();
    }
    this.t = end;
  }
}
const flush = async () => { for (let i = 0; i < 5; i++) await Promise.resolve(); };

const dev: ScaleDevice = { id: 'a', name: 'Decent Scale', rssi: -50 };
const live = (p: Partial<Live> = {}): Live => ({ seq: 0, flags: 1, mode: 1, state: BrewState.Idle, weightCg: 0, flowCgS: 0, elapsedMs: 0, batteryPct: 90, ...p });
const stateFrame = (version = VERSION) => encodeState({ version, mode: 1, state: 0, batteryPct: 90, flags: 1, batteryMv: 3900, doseCg: 0 });

class FakeRadio implements Transport {
  handlers?: LinkHandlers;
  connects = 0;
  failNext = 0;
  written: Uint8Array[] = [];
  disconnected = 0;
  scanDevices: ScaleDevice[] = [];
  scanError?: string;
  version = VERSION;
  scan(onDevice: (d: ScaleDevice) => void, onError: (m: string) => void) {
    this.scanDevices.forEach(onDevice);
    if (this.scanError) onError(this.scanError);
    return () => {};
  }
  async connect(_id: string, h: LinkHandlers): Promise<Link> {
    this.connects++;
    if (this.failNext > 0) { this.failNext--; throw new Error('connect failed'); }
    this.handlers = h;
    return {
      write: async (b) => { this.written.push(b); },
      readState: async () => stateFrame(this.version),
      disconnect: async () => { this.disconnected++; },
    };
  }
}

function setup() {
  const radio = new FakeRadio(), timers = new FakeTimers(), seen: Live[] = [];
  const hooks = { onLive: (l: Live) => seen.push(l), onSummary: jest.fn(), onConnected: jest.fn() };
  const client = new ScaleClient(radio, hooks, timers);
  return { radio, timers, client, seen, hooks };
}

test('scan lists devices strongest first and reports errors', () => {
  const { radio, client } = setup();
  radio.scanDevices = [{ id: 'x', name: 'far', rssi: -90 }, { id: 'y', name: 'near', rssi: -40 }];
  client.startScan();
  expect(client.getSnapshot().devices.map((d) => d.id)).toEqual(['y', 'x']);
  radio.scanError = 'bluetooth is off';
  client.stopScanning(); client.startScan();
  expect(client.getSnapshot().error).toBe('bluetooth is off');
});

test('connect, receive frames, send a command', async () => {
  const { radio, client, seen, hooks } = setup();
  await client.connect(dev);
  expect(client.getSnapshot().status).toBe('connected');
  expect(client.getSnapshot().state?.batteryMv).toBe(3900);
  expect(hooks.onConnected).toHaveBeenCalledWith(dev);
  radio.handlers!.onLive(encodeLive(live({ weightCg: 1234 })));
  expect(client.getSnapshot().live?.weightCg).toBe(1234);
  expect(seen).toHaveLength(1);
  radio.handlers!.onSummary(encodeSummary({ yieldCg: 1, durationMs: 2, doseCg: 3, avgFlowCgS: 4, peakFlowCgS: 5, ratioX100: 6, nPoints: 7 }));
  expect(hooks.onSummary).toHaveBeenCalledWith(expect.objectContaining({ yieldCg: 1, nPoints: 7 }));
  await client.send({ op: 'tare' });
  expect(Array.from(radio.written[0])).toEqual([1]);
});

test('a malformed frame is reported, not thrown, and the next good one still works', async () => {
  const { radio, client } = setup();
  await client.connect(dev);
  radio.handlers!.onLive(new Uint8Array(3));
  expect(client.getSnapshot().error).toMatch(/bad frame/);
  radio.handlers!.onLive(encodeLive(live({ weightCg: 5 })));
  expect(client.getSnapshot().live?.weightCg).toBe(5);
});

test('send while disconnected fails clearly', async () => {
  const { client } = setup();
  await expect(client.send({ op: 'tare' })).rejects.toThrow('not connected');
});

test('reconnects with growing delays after the link drops, and stops asking after the user disconnects', async () => {
  const { radio, client, timers } = setup();
  await client.connect(dev);
  radio.failNext = 2;
  radio.handlers!.onDisconnect('gone');
  expect(client.getSnapshot().status).toBe('reconnecting');
  expect(radio.connects).toBe(1);
  await timers.advance(RECONNECT_DELAYS_MS[0] - 1); expect(radio.connects).toBe(1);
  await timers.advance(1); expect(radio.connects).toBe(2);                 // attempt 1 fails
  await timers.advance(RECONNECT_DELAYS_MS[1]); expect(radio.connects).toBe(3);   // attempt 2 fails
  await timers.advance(RECONNECT_DELAYS_MS[2]); expect(radio.connects).toBe(4);   // attempt 3 works
  expect(client.getSnapshot().status).toBe('connected');
  radio.handlers!.onDisconnect('gone again');
  await timers.advance(RECONNECT_DELAYS_MS[0]);                            // delay restarted from the beginning
  expect(radio.connects).toBe(5);
  await client.disconnect();
  expect(client.getSnapshot().status).toBe('idle');
  radio.handlers!.onDisconnect('late callback');
  await timers.advance(60000);
  expect(radio.connects).toBe(5);
});

test('a link that goes silent is dropped and re-opened', async () => {
  const { radio, client, timers } = setup();
  await client.connect(dev);
  for (let i = 0; i < 3; i++) { await timers.advance(1000); radio.handlers!.onLive(encodeLive(live())); }
  expect(client.getSnapshot().status).toBe('connected');
  await timers.advance(STALE_AFTER_MS + 2000);
  expect(radio.disconnected).toBeGreaterThanOrEqual(1);
  expect(client.getSnapshot().status === 'reconnecting' || radio.connects > 1).toBe(true);
});

test('callbacks from an abandoned link are ignored', async () => {
  const { radio, client } = setup();
  await client.connect(dev);
  const old = radio.handlers!;
  await client.disconnect();
  old.onLive(encodeLive(live({ weightCg: 999 })));
  expect(client.getSnapshot().live).toBeUndefined();
});

test('firmware with a newer protocol version is flagged', async () => {
  const { radio, client } = setup();
  radio.version = VERSION + 1;
  await client.connect(dev);
  expect(client.getSnapshot().versionMismatch).toBe(true);
});

test('subscribers are notified and can unsubscribe', async () => {
  const { client } = setup();
  const fn = jest.fn();
  const off = client.subscribe(fn);
  await client.connect(dev);
  expect(fn).toHaveBeenCalled();
  fn.mockClear(); off();
  await client.disconnect();
  expect(fn).not.toHaveBeenCalled();
});
