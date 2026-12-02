import { BrewRecord } from './recorder';

const g = (cg: number, d = 2) => (cg / 100).toFixed(d);
const esc = (s: string) => (/[",\n]/.test(s) ? `"${s.replace(/"/g, '""')}"` : s);

/** One brew: a few `#` header lines, then t_s,weight_g,flow_g_s. */
export function brewToCsv(r: BrewRecord): string {
  const lines: string[] = [`# brew ${new Date(r.startedAt).toISOString()}`];
  if (r.summary) {
    lines.push(`# yield_g ${g(r.summary.yieldCg)}, dose_g ${g(r.summary.doseCg)}, duration_s ${(r.summary.durationMs / 1000).toFixed(1)}, ratio ${r.summary.ratioX100 ? (r.summary.ratioX100 / 100).toFixed(2) : ''}`);
  }
  if (r.notes.bean) lines.push(`# bean ${r.notes.bean.replace(/\n/g, ' ')}`);
  if (r.notes.grind) lines.push(`# grind ${r.notes.grind.replace(/\n/g, ' ')}`);
  if (r.notes.note) lines.push(`# note ${r.notes.note.replace(/\n/g, ' ')}`);
  if (r.partial) lines.push('# partial: the app connected after this brew started');
  lines.push('t_s,weight_g,flow_g_s');
  for (const p of r.curve) lines.push(`${(p.t / 1000).toFixed(1)},${g(p.w)},${g(p.f)}`);
  return lines.join('\n') + '\n';
}

export const MODE_NAMES = ['weigh', 'pour-over', 'espresso'];

/** All brews, one row each, for a spreadsheet. */
export function historyToCsv(rs: BrewRecord[]): string {
  const rows = ['started,mode,yield_g,dose_g,ratio,duration_s,avg_flow_g_s,peak_flow_g_s,bean,grind,rating,note'];
  for (const r of rs) {
    const s = r.summary;
    rows.push([
      new Date(r.startedAt).toISOString(), MODE_NAMES[r.mode] ?? String(r.mode),
      s ? g(s.yieldCg) : '', s ? g(s.doseCg) : '', s && s.ratioX100 ? (s.ratioX100 / 100).toFixed(2) : '',
      s ? (s.durationMs / 1000).toFixed(1) : '', s ? g(s.avgFlowCgS) : '', s ? g(s.peakFlowCgS) : '',
      esc(r.notes.bean ?? ''), esc(r.notes.grind ?? ''), r.notes.rating ?? '', esc(r.notes.note ?? ''),
    ].join(','));
  }
  return rows.join('\n') + '\n';
}
