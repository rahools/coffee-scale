import AsyncStorage from '@react-native-async-storage/async-storage';
import { BrewRecord } from '../brew/recorder';

export interface HistoryStore {
  list(): Promise<BrewRecord[]>;                // newest first
  get(id: string): Promise<BrewRecord | undefined>;
  save(r: BrewRecord): Promise<void>;           // insert or replace by id
  remove(id: string): Promise<void>;
}

export class MemoryHistory implements HistoryStore {
  private m = new Map<string, BrewRecord>();
  async list() { return [...this.m.values()].sort((a, b) => b.startedAt - a.startedAt); }
  async get(id: string) { return this.m.get(id); }
  async save(r: BrewRecord) { this.m.set(r.id, structuredClone(r)); }
  async remove(id: string) { this.m.delete(id); }
}

const INDEX = 'brews.index.v1';
const key = (id: string) => `brew.v1:${id}`;

/** One AsyncStorage entry per brew (curves are large) plus an index of ids. */
export class AsyncHistory implements HistoryStore {
  private async ids(): Promise<string[]> {
    try { return JSON.parse((await AsyncStorage.getItem(INDEX)) ?? '[]'); } catch { return []; }
  }
  async list() {
    const out: BrewRecord[] = [];
    for (const id of await this.ids()) { const r = await this.get(id); if (r) out.push(r); }
    return out.sort((a, b) => b.startedAt - a.startedAt);
  }
  async get(id: string) {
    try { const s = await AsyncStorage.getItem(key(id)); return s ? (JSON.parse(s) as BrewRecord) : undefined; } catch { return undefined; }
  }
  async save(r: BrewRecord) {
    await AsyncStorage.setItem(key(r.id), JSON.stringify(r));
    const ids = await this.ids();
    if (!ids.includes(r.id)) await AsyncStorage.setItem(INDEX, JSON.stringify([...ids, r.id]));
  }
  async remove(id: string) {
    await AsyncStorage.removeItem(key(id));
    await AsyncStorage.setItem(INDEX, JSON.stringify((await this.ids()).filter((x) => x !== id)));
  }
}
