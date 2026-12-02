#!/usr/bin/env python3
"""Measure a recorded trace against the D7 accuracy targets.

  tools/metrics.py data/traces/rest_10min.csv --cpk 430000 [--from 5 --to 600] [--json]

Runs the trace through bin/replay (build with `make -C tools`), then reports:
  rate and dropped samples, raw noise (rms, detrended), drift, smoothed noise, display flicker,
  stable fraction, and any auto-start/stop events.
Use a window (--from/--to, seconds) on a resting-scale section for the noise and drift numbers.
"""
import argparse
import json
import math
import statistics
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPLAY = HERE / "bin" / "replay"

# D7 levels (Must / Target / Stretch) for the metrics this script can compute
TARGETS = {
    "noise_g_rms": (0.10, 0.05, 0.03),
    "display_changes_per_min": (6.0, 2.0, 0.5),
}


def load_trace(path):
    seqs, ts, raw = [], [], []
    for line in Path(path).read_text().splitlines():
        if line.startswith("D,"):
            line = line[2:]
        p = line.split(",")
        if len(p) != 3:
            continue
        try:
            seqs.append(int(p[0])); ts.append(int(p[1])); raw.append(int(p[2]))
        except ValueError:
            continue
    if not raw:
        raise SystemExit(f"no samples in {path}")
    return seqs, ts, raw


def detrended_rms(t, y):
    """RMS of y after removing a least-squares line (so slow drift does not count as noise). Returns (rms, slope per second)."""
    n = len(y)
    if n < 3:
        return float("nan"), float("nan")
    tm, ym = sum(t) / n, sum(y) / n
    sxx = sum((a - tm) ** 2 for a in t)
    slope = sum((a - tm) * (b - ym) for a, b in zip(t, y)) / sxx if sxx else 0.0
    res = [b - (ym + slope * (a - tm)) for a, b in zip(t, y)]
    return math.sqrt(sum(r * r for r in res) / n), slope


def level(value, key):
    must, target, stretch = TARGETS[key]
    if value <= stretch:
        return "Stretch"
    if value <= target:
        return "Target"
    if value <= must:
        return "Must"
    return "MISS"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("trace")
    ap.add_argument("--cpk", type=int, required=True, help="raw counts per kg")
    ap.add_argument("--offset", type=int, help="raw counts at no load (default: mean of the first second)")
    ap.add_argument("--from", dest="t_from", type=float, default=0.0, help="window start, seconds")
    ap.add_argument("--to", dest="t_to", type=float, default=float("inf"), help="window end, seconds")
    ap.add_argument("--auto", action="store_true", help="enable auto-start/stop in the replay")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()

    if not REPLAY.exists():
        raise SystemExit("bin/replay missing: run `make -C tools`")

    seqs, ts_us, raw = load_trace(a.trace)
    dur = (ts_us[-1] - ts_us[0]) / 1e6
    dts = [(b - a_) / 1e6 for a_, b in zip(ts_us, ts_us[1:])]
    rate = 1.0 / statistics.median(dts) if dts else float("nan")
    dropped = sum(max(0, b - a_ - 1) for a_, b in zip(seqs, seqs[1:]))
    saturated = sum(1 for r in raw if r >= 8388607 or r <= -8388608)

    cmd = [str(REPLAY), a.trace, "--cpk", str(a.cpk)] + (["--offset", str(a.offset)] if a.offset is not None else []) + (["--auto"] if a.auto else [])
    out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.splitlines()[1:]
    rows = [tuple(int(x) for x in line.split(",")) for line in out]
    # columns: ts_ms, raw, gross_cg, net_cg, shown_cg, flow, stable, event
    win = [r for r in rows if a.t_from <= r[0] / 1000 <= a.t_to]
    if len(win) < 10:
        raise SystemExit("window has too few samples")
    t = [r[0] / 1000 for r in win]

    raw_g = [(r[1] - rows[0][1]) * 1000.0 / a.cpk for r in win]     # grams relative to the first sample
    raw_rms, raw_slope = detrended_rms(t, raw_g)
    gross_g = [r[2] / 100.0 for r in win]
    sm_rms, sm_slope = detrended_rms(t, gross_g)
    shown_changes = sum(1 for x, y in zip(win, win[1:]) if x[4] != y[4])
    span_min = (t[-1] - t[0]) / 60.0
    result = {
        "samples": len(raw), "duration_s": round(dur, 2), "rate_hz": round(rate, 2),
        "dropped": dropped, "saturated": saturated,
        "window_s": [round(t[0], 2), round(t[-1], 2)],
        "raw_noise_g_rms": round(raw_rms, 4),
        "smoothed_noise_g_rms": round(sm_rms, 4),
        "drift_g_per_min": round(sm_slope * 60.0, 4),
        "smoothed_p2p_g": round(max(gross_g) - min(gross_g), 3),
        "display_changes_per_min": round(shown_changes / span_min, 2) if span_min > 0 else None,
        "stable_fraction": round(sum(r[6] for r in win) / len(win), 3),
        "events": [{"t_s": r[0] / 1000, "event": "start" if r[7] == 1 else "stop"} for r in rows if r[7]],
    }
    result["noise_level"] = level(sm_rms, "noise_g_rms")
    if result["display_changes_per_min"] is not None:
        result["flicker_level"] = level(result["display_changes_per_min"], "display_changes_per_min")

    if a.json:
        json.dump(result, sys.stdout, indent=2)
        print()
        return
    print(f"trace      {a.trace}: {result['samples']} samples, {result['duration_s']} s, {result['rate_hz']} Hz, "
          f"{dropped} dropped, {saturated} saturated")
    print(f"window     {result['window_s'][0]} .. {result['window_s'][1]} s")
    print(f"raw noise  {result['raw_noise_g_rms']:.3f} g rms (detrended)")
    print(f"smoothed   {result['smoothed_noise_g_rms']:.3f} g rms -> {result['noise_level']} (Must 0.10 / Target 0.05 / Stretch 0.03)")
    print(f"drift      {result['drift_g_per_min']:+.3f} g/min, smoothed peak-to-peak {result['smoothed_p2p_g']} g")
    print(f"display    {result['display_changes_per_min']} changes/min -> {result.get('flicker_level')}, stable {result['stable_fraction']*100:.1f}%")
    for e in result["events"]:
        print(f"event      {e['event']} at {e['t_s']:.2f} s")


if __name__ == "__main__":
    main()
