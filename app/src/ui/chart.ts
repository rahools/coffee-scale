import { Sample } from '../brew/recorder';

export interface Box { w: number; h: number; padL: number; padR: number; padT: number; padB: number }

/** A "nice" axis maximum at or above v, from a 1-2-5 sequence. */
export function niceMax(v: number): number {
  if (v <= 0) return 1;
  const e = Math.pow(10, Math.floor(Math.log10(v)));
  for (const m of [1, 2, 5, 10]) if (m * e >= v) return m * e;
  return 10 * e;
}

/** SVG path for a series. xMax in ms; values are mapped from [lo, hi] onto the plot height (hi at the top). */
export function seriesPath(pts: Sample[], pick: (s: Sample) => number, box: Box, xMax: number, lo: number, hi: number): string {
  if (pts.length === 0 || xMax <= 0 || hi <= lo) return '';
  const pw = box.w - box.padL - box.padR, ph = box.h - box.padT - box.padB;
  return pts.map((p, i) => {
    const x = box.padL + Math.min(1, p.t / xMax) * pw;
    const y = box.padT + (1 - Math.max(0, Math.min(1, (pick(p) - lo) / (hi - lo)))) * ph;
    return `${i ? 'L' : 'M'}${x.toFixed(1)} ${y.toFixed(1)}`;
  }).join(' ');
}

/** Keep at most n points (every k-th plus the last) so long brews draw quickly. */
export function thin<T>(a: T[], n: number): T[] {
  if (a.length <= n) return a;
  const k = Math.ceil(a.length / n), out = a.filter((_, i) => i % k === 0);
  if (out[out.length - 1] !== a[a.length - 1]) out.push(a[a.length - 1]);
  return out;
}
