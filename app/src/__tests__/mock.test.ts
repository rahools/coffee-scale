import { ScaleClient, Timers } from '../ble/client';
import { Clock, MockTransport } from '../ble/mock';
import { BrewRecorder, BrewRecord } from '../brew/recorder';
import { BrewState, Mode, decentWeight } from '../protocol/codec';

/** One manual clock for everything: radio ticks, client timers, recorder time. */
class Sim implements Clock, Timers {
  t = 0; private jobs: { id: number; at: number; every?: number; fn: () => void }[] = []; private n = 0;
  setInterval(fn: () => void, ms: number) { const id = ++this.n; this.jobs.push({ id, at: this.t + ms, every: ms, fn }); return id; }
  clearInterval(h: unknown) { this.jobs = this.jobs.filter((j) => j.id !== h); }
  setTimeout(fn: () => void, ms: number) { const id = ++this.n; this.jobs.push({ id, at: this.t + ms, fn }); return id; }
  clearTimeout(h: unknown) { this.clearInterval(h); }
  now() { return this.t; }
  async run(ms: number) {
    const end = this.t + ms;
    for (;;) {
      this.jobs.sort((a, b) => a.at - b.at);
      const j = this.jobs[0];
      if (!j || j.at > end) break;
      this.t = j.at;
      if (j.every) j.at += j.every; else this.jobs.shift();
      j.fn();
      for (let i = 0; i < 4; i++) await Promise.resolve();
    }
    this.t = end;
  }
}

function rig() {
  const sim = new Sim();
  const radio = new MockTransport(sim, async () => { /* connect immediately */ });
  const records: BrewRecord[] = [];
  const recorder = new BrewRecorder({ onRecord: (r) => records.push(r) }, () => 1_700_000_000_000 + sim.t);
  const client = new ScaleClient(radio, { onLive: (l) => recorder.push(l), onSummary: (s) => recorder.summary(s) }, sim);
  return { sim, radio, client, records };
}
const DEV = { id: 'mock-0', name: 'Demo scale' };

test('a whole pour-over: connect, start, watch it pour, stop, get a record', async () => {
  const { sim, client, records } = rig();
  await client.connect(DEV);
  await client.send({ op: 'mode', mode: Mode.PourOver });
  await client.send({ op: 'start' });
  await sim.run(130_000);
  expect(client.getSnapshot().live!.state).toBe(BrewState.Running);
  expect(client.getSnapshot().live!.weightCg).toBeGreaterThan(25000);       // ~300 g poured
  await client.send({ op: 'stop' });
  await sim.run(500);
  expect(records).toHaveLength(1);
  const r = records[0];
  expect(r.mode).toBe(Mode.PourOver);
  expect(r.summary!.yieldCg).toBeGreaterThan(25000);
  expect(r.summary!.durationMs).toBeGreaterThan(125_000);
  expect(r.summary!.peakFlowCgS).toBeGreaterThan(400);
  expect(r.curve.length).toBeGreaterThan(1000);
  expect(r.curve[r.curve.length - 1].t).toBeLessThanOrEqual(r.summary!.durationMs);
  expect(r.partial).toBeUndefined();
});

test('espresso records the dose and a sensible ratio', async () => {
  const { sim, client, records } = rig();
  await client.connect(DEV);
  await client.send({ op: 'mode', mode: Mode.Espresso });
  await client.send({ op: 'start' });
  await sim.run(40_000);
  await client.send({ op: 'stop' });
  await sim.run(300);
  const s = records[0].summary!;
  expect(s.doseCg).toBe(1800);
  expect(s.ratioX100).toBeGreaterThan(180);
  expect(s.ratioX100).toBeLessThan(220);
});

test('commands change the scale and rejected ones surface as errors', async () => {
  const { sim, client } = rig();
  await client.connect(DEV);
  await client.send({ op: 'autoStart', on: false });
  await sim.run(300);
  expect(client.getSnapshot().state!.flags & 1).toBe(0);
  await client.send({ op: 'start' });
  await sim.run(300);
  await client.send({ op: 'reset' });
  await sim.run(300);
  expect(client.getSnapshot().live!.state).toBe(BrewState.Idle);
  // the transport rejects what the firmware would reject
  await expect((client as any).link.write(Uint8Array.of(0x7f))).rejects.toThrow(/rejected/);
});

test('the radio dropping mid-brew reconnects and the recording carries on as the same brew', async () => {
  const { sim, radio, client, records } = rig();
  await client.connect(DEV);
  await client.send({ op: 'start' });
  await sim.run(5_000);
  radio.dropLink();
  expect(client.getSnapshot().status).toBe('reconnecting');
  await sim.run(1_500);
  expect(client.getSnapshot().status).toBe('connected');
  await sim.run(2_000);
  await client.send({ op: 'stop' });
  await sim.run(300);
  expect(records).toHaveLength(1);
  expect(records[0].curve.length).toBeGreaterThan(40);       // the gap is just missing samples
});

test('the Decent frame from the mock matches the codec', () => {
  expect(decentWeight(1005, true)[3]).toBe(101);
});
