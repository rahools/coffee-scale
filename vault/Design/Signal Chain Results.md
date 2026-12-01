---
tags: [design, algorithms, results]
---
# Signal Chain Results

Status 2026-12-01: **host-side implementation done, tuned on synthetic signals only.** Every number below must be re-checked on real load-cell traces in M1/M2. Treat the parameters as starting values, not tuned values. Design background is in [[Core Algorithms]]; targets are in [[Milestones and TODO]] (D7).

Code: `firmware/components/scale_core` (pure C, no floats). Tests: `pio test -e native` (25 cases, also run in CI).

## Chain
`raw counts → centigrams (scale_units) → median(5) → adaptive smoothing → tare → { rest average + hysteresis → display, stability, flow regression, auto-start/stop }`

| Stage | Module | Default | Why |
|---|---|---|---|
| Median | `scale_filter` | 5 samples | Kills single-sample spikes without lag on steps |
| Adaptive smoothing | `scale_filter` | k 1/8 slow, 3/4 fast, dead zone 0.45 g, full speed at 1.5 g error | Heavy smoothing at rest, fast on real changes |
| Rest average | `scale_chain` | extra 1/32 per sample while stable | Stops a resting value from flickering |
| Display | `scale_filter` | 0.1 g steps, 0.05 g hysteresis, snap to 0.0 within 0.06 g when stable | No `-0.0`, no flicker |
| Stability | `scale_stable` | 16 samples (0.2 s) within 0.15 g | 0.10 g was unstable 7% of the time at rest |
| Zero tracking | `scale_stable` | 1 cg/s max, only within 0.3 g of zero | Absorbs slow drift, never a real load |
| Flow | `scale_flow` | slope over 8 points × 100 ms | ~0.4 s lag |
| Auto start/stop | `scale_auto` | start at +2 g held 0.3 s with flow ≥ 0.2 g/s; stop after flow < 0.25 g/s for 3 s | See ignore rules below |

Auto-start ignores a **bump** (rise that falls back inside the 0.3 s hold) and a **step** of ≥ 20 g within 150 ms (kettle or cup placed): it waits until the scale is stable again and re-learns the baseline. The START event carries a back-dated start time (when the weight first left the baseline).

## Findings from the synthetic runs (noise model: 0.14 g rms per raw sample, from the M0 budget)
| Metric | Result | D7 level |
|---|---|---|
| Smoothed noise at rest | **0.037 g rms** (budget predicted 0.035 g) | Target ≤ 0.05 ✔ |
| Settle to 0.1 g after a 20 g step | ≤ 0.5 s (asserted in test) | Target ✔ |
| Display changes, resting weight | 0 to 4 in 116 s; worst case on a rounding boundary ~1 per 20 s | acceptable, check on hardware |
| Pour 4 g/s: timer start | 0.28 s after first water | |
| Pour 4 g/s: auto-stop | 3.8 s after the pour ended (3 s hold + lag) | |
| Bump, kettle placed, 0.2 g/min drift | no false start | ✔ |

### What the tuning taught us
1. **Adaptive smoothing must ignore noise.** The first version sped up in proportion to error, so noise excursions made the filter faster and noisier (rms 5+ cg). The dead zone (≈ 3× raw noise rms) fixed it.
2. **Hysteresis alone can't stop boundary flicker.** Even 0.11 g of hysteresis still flipped every ~12 s. Averaging harder while stable fixed it.
3. **The stability band has to match the noise.** 4× smoothed rms (0.15 g), not 0.1 g.
4. **The stop threshold must clear the flow noise.** 0.1 g/s was inside it (the stop fired 8 s late); 0.25 g/s works.
5. **Zero tracking leaves up to ~0.07 g residual**, so the display snaps to zero when stable near zero.

## Still to do (needs hardware, M1)
- Replace the noise model with real traces (rest, drift, pours, bump, kettle) and re-tune.
- Check 80 SPS timing and whether the noise is really white (the model assumes it is).
- Flow-rate accuracy against a known pour (needs a reference), lag while pouring, hot-brew drift.
- `tools/metrics.py` to compute these automatically from a trace.
