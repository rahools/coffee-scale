/** Display formatting. Weight comes in centigrams (0.01 g); the scale itself shows 0.1 g, the app shows the same. */
export const OZ_PER_G = 0.03527396;

export function fmtWeight(cg: number, oz = false): string {
  if (oz) return (Math.round((cg / 100) * OZ_PER_G * 100) / 100).toFixed(2);
  const dg = cg >= 0 ? Math.floor((cg + 5) / 10) : -Math.floor((-cg + 5) / 10);
  const v = dg / 10;
  return (Object.is(v, -0) ? 0 : v).toFixed(1);
}

export function fmtTime(ms: number): string {
  const s = Math.floor(ms / 1000);
  return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
}

export const fmtFlow = (cgS: number) => (cgS / 100).toFixed(1);

export function fmtRatio(ratioX100: number): string {
  return ratioX100 > 0 ? `1:${(ratioX100 / 100).toFixed(1)}` : '–';
}

export function fmtDate(epochMs: number): string {
  const d = new Date(epochMs);
  const p = (n: number) => String(n).padStart(2, '0');
  return `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())} ${p(d.getHours())}:${p(d.getMinutes())}`;
}
