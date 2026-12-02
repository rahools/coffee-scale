#!/usr/bin/env python3
"""Generate a synthetic raw HX711 trace in the firmware's CSV format ("D,seq,ts_us,raw").

Noise model (M0 budget): ~0.14 g rms per sample at 80 SPS. Counts per kg default 430000, which is what
a 1 mV/V cell at 3.3 V excitation and gain 128 should give (verify on the bench).

scenarios: rest | pour | bump | kettle
"""
import argparse
import random
import sys


def weight_g(scenario: str, t: float) -> float:
    base = 300.0  # dripper + server
    if scenario == "rest":
        return base
    if scenario == "pour":  # 4 g/s from 5 s to 35 s
        return base + 4.0 * max(0.0, min(t, 35.0) - 5.0)
    if scenario == "bump":  # 3 g for 80 ms at 10 s
        return base + (3.0 if 10.0 <= t < 10.08 else 0.0)
    if scenario == "kettle":  # +400 g placed over 60 ms at 10 s
        return base + 400.0 * min(1.0, max(0.0, (t - 10.0) / 0.06))
    raise SystemExit(f"unknown scenario {scenario}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("scenario", choices=["rest", "pour", "bump", "kettle"])
    ap.add_argument("--seconds", type=float, default=60.0)
    ap.add_argument("--cpk", type=int, default=430000, help="raw counts per kg")
    ap.add_argument("--zero", type=int, default=120000, help="raw counts at no load")
    ap.add_argument("--noise-g", type=float, default=0.14)
    ap.add_argument("--rate", type=float, default=80.0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--out", default="-")
    a = ap.parse_args()

    rng = random.Random(a.seed)
    out = sys.stdout if a.out == "-" else open(a.out, "w")
    dt_us = round(1e6 / a.rate)
    n = int(a.seconds * a.rate)
    for i in range(n):
        t = i * dt_us / 1e6
        g = weight_g(a.scenario, t) + rng.gauss(0.0, a.noise_g)
        raw = round(a.zero + g * a.cpk / 1000.0)
        out.write(f"D,{i},{1_000_000 + i * dt_us},{raw}\n")
    if out is not sys.stdout:
        out.close()


if __name__ == "__main__":
    main()
