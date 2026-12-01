---
tags: [research, firmware]
---
# Core Algorithms

## Sampling
- HX711 outputs 10 or 80 SPS, chosen by the RATE pin (**verify** your breakout: many boards tie RATE low = 10 SPS; you may need to cut a trace/jumper to get 80). Use **80 SPS** for responsiveness.
- Read in a dedicated FreeRTOS task driven by the DOUT-low (data ready) interrupt; push samples to a queue.
- Raw → grams: `g = (raw − offset) × scale`, two-point calibration with a known mass (store in NVS).

## Filtering (the core of "feels like a good scale")
- Median-of-3/5 to kill spikes, then an **adaptive exponential/Kalman filter**: heavy smoothing when the weight is stable, light smoothing when it's changing fast.
- **Display rounding with hysteresis** so 0.1 g doesn't flicker (change displayed value only when |Δ| > ~0.07 g, or when stable for N samples).
- **Stability detection**: std-dev of last ~0.5 s below a threshold → "stable" flag (needed for tare, auto-start, dose-done).
- Zero tracking: slowly track drift near zero when empty (small window ±0.3 g, only when stable).

## Tare
- Short tare on press; **auto-tare** in espresso mode when a stable load > X g (cup placed) is detected after being empty.

## Flow rate
- Slope of weight over a sliding window (~0.5–1 s) via linear regression; display smoothed g/s. Flow is the derivative, so filter the output more than the weight. Shown as number and a bar.

## Auto-start / auto-stop (reliable version)
- **Start** when, after tare, weight rises by > ~1–2 g **and** flow > ~0.5 g/s sustained ≥ 200–300 ms; ignore a single large step (kettle placed on scale).
- **Stop** (espresso): flow < 0.1 g/s for ~2–3 s after having flowed. Pour-over: manual stop or recipe end.
- Always allow **resume** (a pain point on Acaia Pearl per [Gear Patrol](https://www.gearpatrol.com/?p=16838)).

## Anti-error features
- Overload warning (> rated capacity).
- Drift/temperature: warm-up period after wake; re-zero prompt.
- Battery sag causes HX711 offset shift if the supply isn't regulated — power HX711 from the regulated 3.3 V rail.

## Brew logging
Record (t, weight, flow) at ~10 Hz into RAM (a 5-minute brew ≈ 3000 points ≈ 12–20 KB) and stream or summarize at end: total yield, ratio, time, peak/avg flow.
