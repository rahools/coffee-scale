import { fmtDate, fmtFlow, fmtRatio, fmtTime, fmtWeight } from '../ui/format';
import { niceMax, seriesPath, thin } from '../ui/chart';

test('weight shows 0.1 g like the scale does, rounding half away from zero, never "-0.0"', () => {
  expect(fmtWeight(0)).toBe('0.0');
  expect(fmtWeight(1004)).toBe('10.0');
  expect(fmtWeight(1005)).toBe('10.1');
  expect(fmtWeight(-1005)).toBe('-10.1');
  expect(fmtWeight(-3)).toBe('0.0');
  expect(fmtWeight(111800)).toBe('1118.0');
  expect(fmtWeight(10000, true)).toBe('3.53');
});
test('time, flow, ratio, date', () => {
  expect(fmtTime(0)).toBe('0:00');
  expect(fmtTime(59_999)).toBe('0:59');
  expect(fmtTime(125_000)).toBe('2:05');
  expect(fmtTime(3_700_000)).toBe('61:40');
  expect(fmtFlow(-50)).toBe('-0.5');
  expect(fmtFlow(1234)).toBe('12.3');
  expect(fmtRatio(203)).toBe('1:2.0');
  expect(fmtRatio(0)).toBe('–');
  expect(fmtDate(new Date(2026, 11, 2, 8, 5).getTime())).toBe('2026-12-02 08:05');
});
test('niceMax picks 1-2-5 steps', () => {
  expect([0, 0.7, 1, 1.1, 2.1, 4.9, 5.1, 70, 340, 999].map(niceMax)).toEqual([1, 1, 1, 2, 5, 5, 10, 100, 500, 1000]);
});
test('seriesPath maps time to x and value to y, clamped to the plot', () => {
  const box = { w: 120, h: 70, padL: 10, padR: 10, padT: 10, padB: 10 };
  const pts = [{ t: 0, w: 0, f: 0 }, { t: 500, w: 50, f: 0 }, { t: 1000, w: 100, f: 0 }, { t: 2000, w: 500, f: 0 }];
  expect(seriesPath(pts, (p) => p.w, box, 1000, 0, 100)).toBe('M10.0 60.0 L60.0 35.0 L110.0 10.0 L110.0 10.0');
  expect(seriesPath([], (p) => p.w, box, 1000, 0, 100)).toBe('');
  expect(seriesPath(pts, (p) => p.w, box, 0, 0, 100)).toBe('');
});
test('thin keeps the last point and the cap', () => {
  const a = Array.from({ length: 1000 }, (_, i) => i);
  const t = thin(a, 100);
  expect(t.length).toBeLessThanOrEqual(101);
  expect(t[t.length - 1]).toBe(999);
  expect(thin([1, 2, 3], 100)).toEqual([1, 2, 3]);
});
