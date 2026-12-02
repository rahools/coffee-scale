import AsyncStorage from '@react-native-async-storage/async-storage';
import React, { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState, useSyncExternalStore } from 'react';
import { ClientSnapshot, ScaleClient } from '../ble/client';
import { MockTransport } from '../ble/mock';
import { Transport } from '../ble/transport';
import { BrewRecord, BrewRecorder } from '../brew/recorder';
import { AsyncHistory } from '../storage/history';

interface Ctx {
  client: ScaleClient;
  recorder: BrewRecorder;
  demo: boolean;            // true when the demo scale is in use
  notice?: string;
  setDemo(on: boolean): void;
  records: BrewRecord[];
  refresh(): Promise<void>;
  saveRecord(r: BrewRecord): Promise<void>;
  removeRecord(id: string): Promise<void>;
}
const C = createContext<Ctx | null>(null);

const SETTINGS = 'app.settings.v1';
interface Saved { demo?: boolean; lastDevice?: { id: string; name: string } }
const loadSaved = async (): Promise<Saved> => { try { return JSON.parse((await AsyncStorage.getItem(SETTINGS)) ?? '{}'); } catch { return {}; } };
const store = async (patch: Saved) => { try { await AsyncStorage.setItem(SETTINGS, JSON.stringify({ ...(await loadSaved()), ...patch })); } catch { /* not fatal */ } };

function makeTransport(demo: boolean): Transport {
  if (demo) return new MockTransport();
  // Loaded only now: the native module does not exist in Expo Go or on the web.
  const { PlxTransport } = require('../ble/plx') as typeof import('../ble/plx');
  return new PlxTransport();
}

export function ScaleProvider({ children }: { children: React.ReactNode }) {
  const [ready, setReady] = useState(false);
  const [demo, setDemoState] = useState<boolean>(__DEV__);
  const [records, setRecords] = useState<BrewRecord[]>([]);
  const [last, setLast] = useState<Saved['lastDevice']>();
  const history = useMemo(() => new AsyncHistory(), []);

  const refresh = useCallback(async () => setRecords(await history.list()), [history]);

  useEffect(() => {
    (async () => {
      const s = await loadSaved();
      if (s.demo !== undefined) setDemoState(s.demo);
      setLast(s.lastDevice);
      await refresh();
      setReady(true);
    })();
  }, [refresh]);

  const recorder = useRef<BrewRecorder>(null as unknown as BrewRecorder);
  const { client, notice, mocked } = useMemo(() => {
    if (!ready) return { client: undefined as unknown as ScaleClient, notice: undefined as string | undefined, mocked: true };
    const rec = new BrewRecorder({
      onRecord: async (r) => {
        const old = await history.get(r.id);
        await history.save(old ? { ...r, notes: old.notes } : r);     // a resumed brew keeps the notes typed so far
        await refresh();
      },
    });
    recorder.current = rec;
    let transport: Transport, note: string | undefined;
    try { transport = makeTransport(demo); }
    catch (e) {
      transport = new MockTransport();
      note = `Bluetooth is not available in this build (${e instanceof Error ? e.message : e}). Showing the demo scale; use a development build on the phone.`;
    }
    const c = new ScaleClient(transport, {
      onLive: (l) => rec.push(l),
      onSummary: (s) => rec.summary(s),
      onConnected: (d) => { if (!demo && !note) void store({ lastDevice: { id: d.id, name: d.name } }); },
    });
    return { client: c, notice: note, mocked: demo || !!note };
  }, [ready, demo, history, refresh]);

  // Reconnect to the last scale on start (or to the demo scale).
  useEffect(() => {
    if (!client) return;
    if (mocked) void client.connect({ id: 'mock-0', name: 'Demo scale' });
    else if (last) void client.connect(last);
    return () => { void client.disconnect(); };
  }, [client, mocked]);  // eslint-disable-line react-hooks/exhaustive-deps

  const setDemo = useCallback((on: boolean) => { setDemoState(on); void store({ demo: on }); }, []);
  const saveRecord = useCallback(async (r: BrewRecord) => { await history.save(r); await refresh(); }, [history, refresh]);
  const removeRecord = useCallback(async (id: string) => { await history.remove(id); await refresh(); }, [history, refresh]);

  if (!ready || !client) return null;
  return <C.Provider value={{ client, recorder: recorder.current, demo: mocked, notice, setDemo, records, refresh, saveRecord, removeRecord }}>{children}</C.Provider>;
}

export function useScaleContext(): Ctx {
  const c = useContext(C);
  if (!c) throw new Error('ScaleProvider missing');
  return c;
}

export function useScale(): ClientSnapshot {
  const { client } = useScaleContext();
  return useSyncExternalStore(client.subscribe, client.getSnapshot);
}
