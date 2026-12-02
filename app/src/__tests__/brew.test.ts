import AsyncStorage from '@react-native-async-storage/async-storage';
import { BrewRecorder, BrewRecord } from '../brew/recorder';
import { brewToCsv, historyToCsv } from '../brew/csv';
import { BrewState, Live, Summary } from '../protocol/codec';
import { MemoryHistory, AsyncHistory } from '../storage/history';

const L = (state: number, elapsedMs: number, weightCg = 0, flowCgS = 0): Live =>
  ({ seq: 0, flags: 1, mode: 1, state, weightCg, flowCgS, elapsedMs, batteryPct: 80 });
const SUM = (yieldCg: number, durationMs: number): Summary =>
  ({ yieldCg, durationMs, doseCg: 1800, avgFlowCgS: 250, peakFlowCgS: 500, ratioX100: 200, nPoints: 10 });

function rec() {
  const out: BrewRecord[] = [];
  const r = new BrewRecorder({ onRecord: (x) => out.push(x) }, () => 1_700_000_000_000);
  return { r, out };
}

describe('BrewRecorder', () => {
  test('records only while running, spaced at least 100 ms, and saves on the summary', () => {
    const { r, out } = rec();
    r.push(L(BrewState.Idle, 0));
    r.push(L(BrewState.Armed, 0));
    expect(r.current).toBeUndefined();
    for (let t = 0; t <= 2000; t += 50) r.push(L(BrewState.Running, t, t));
    expect(r.current!.curve).toHaveLength(21);                 // every 100 ms: 0, 100 ... 2000
    expect(r.current!.partial).toBeUndefined();
    r.push(L(BrewState.Stopped, 2000, 2000));
    r.summary(SUM(2000, 2000));
    expect(out).toHaveLength(1);
    expect(out[0].summary!.yieldCg).toBe(2000);
    expect(out[0].id).toBe(new Date(1_700_000_000_000 - 0).toISOString());
  });

  test('stop and resume extend the same brew; the second stop replaces the summary', () => {
    const { r, out } = rec();
    for (let t = 0; t <= 1000; t += 100) r.push(L(BrewState.Running, t, t));
    r.push(L(BrewState.Stopped, 1000, 1000)); r.summary(SUM(1000, 1000));
    r.push(L(BrewState.Stopped, 1000, 1000));
    for (let t = 1100; t <= 2000; t += 100) r.push(L(BrewState.Running, t, t));
    r.push(L(BrewState.Stopped, 2000, 2000)); r.summary(SUM(2000, 2000));
    expect(out).toHaveLength(2);
    expect(out[0].id).toBe(out[1].id);
    expect(out[1].curve).toHaveLength(21);
    expect(out[1].curve[20].w).toBe(2000);
    expect(out[0].curve).toHaveLength(11);                    // the first save is a snapshot, not a live reference
  });

  test('a reset (idle) ends the brew: the next one is a new record', () => {
    const { r, out } = rec();
    r.push(L(BrewState.Running, 0)); r.push(L(BrewState.Running, 200)); r.summary(SUM(1, 200));
    r.push(L(BrewState.Idle, 0));
    expect(r.current).toBeUndefined();
    r.push(L(BrewState.Running, 0)); r.push(L(BrewState.Running, 300)); r.summary(SUM(2, 300));
    expect(out).toHaveLength(2);
    expect(out[0].curve).toHaveLength(2);
    expect(out[1].curve).toHaveLength(2);
  });

  test('joining a brew in progress is marked partial', () => {
    const { r } = rec();
    r.push(L(BrewState.Running, 42_000, 9000));
    expect(r.current!.partial).toBe(true);
    expect(r.current!.startedAt).toBe(1_700_000_000_000 - 42_000);
  });

  test('a summary with nothing recorded is ignored', () => {
    const { r, out } = rec();
    r.summary(SUM(1, 1));
    expect(out).toHaveLength(0);
  });
});

const record = (over: Partial<BrewRecord> = {}): BrewRecord => ({
  id: 'r1', startedAt: Date.UTC(2026, 11, 2, 8, 30, 0), mode: 1, notes: {},
  curve: [{ t: 0, w: 0, f: 0 }, { t: 100, w: 55, f: 550 }, { t: 200, w: 1234, f: -5 }],
  summary: SUM(1234, 200), ...over,
});

describe('csv', () => {
  test('one brew', () => {
    const csv = brewToCsv(record({ notes: { bean: 'Ethiopia, washed', note: 'line1\nline2' }, partial: true }));
    expect(csv.split('\n')).toEqual([
      '# brew 2026-12-02T08:30:00.000Z',
      '# yield_g 12.34, dose_g 18.00, duration_s 0.2, ratio 2.00',
      '# bean Ethiopia, washed',
      '# note line1 line2',
      '# partial: the app connected after this brew started',
      't_s,weight_g,flow_g_s',
      '0.0,0.00,0.00', '0.1,0.55,5.50', '0.2,12.34,-0.05', '',
    ]);
  });
  test('history escapes commas and quotes, and tolerates a brew without a summary', () => {
    const csv = historyToCsv([record({ notes: { bean: 'a, "b"', rating: 4 } }), record({ id: 'r2', summary: undefined, mode: 2 })]).split('\n');
    expect(csv[0]).toMatch(/^started,mode,yield_g/);
    expect(csv[1]).toBe('2026-12-02T08:30:00.000Z,pour-over,12.34,18.00,2.00,0.2,2.50,5.00,"a, ""b""",,4,');
    expect(csv[2]).toBe('2026-12-02T08:30:00.000Z,espresso,,,,,,,,,,');
  });
});

describe.each([['memory', () => new MemoryHistory()], ['async-storage', () => new AsyncHistory()]])('history store (%s)', (_n, make) => {
  beforeEach(async () => { await AsyncStorage.clear(); });
  test('save, replace, list newest first, remove', async () => {
    const h = make();
    await h.save(record({ id: 'old', startedAt: 1000 }));
    await h.save(record({ id: 'new', startedAt: 2000 }));
    await h.save(record({ id: 'old', startedAt: 1000, notes: { bean: 'x' } }));     // replaces, no duplicate
    const all = await h.list();
    expect(all.map((r) => r.id)).toEqual(['new', 'old']);
    expect((await h.get('old'))!.notes.bean).toBe('x');
    await h.remove('new');
    expect((await h.list()).map((r) => r.id)).toEqual(['old']);
    expect(await h.get('new')).toBeUndefined();
  });
});
