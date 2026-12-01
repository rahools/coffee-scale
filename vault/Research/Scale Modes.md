---
tags: [research, design]
---
# Scale Modes

Recommendation: a **small set of generic modes**, with brew-method specifics expressed as **recipes** that run inside a mode (see [[Brew Methods and Recipes]]). Avoid one hard-coded mode per brew method.

## Generic modes
| Mode | Behaviour | Display |
|---|---|---|
| **Weigh** | Plain scale; tare; unit g/oz | Big weight |
| **Timer / Pour-over** | Weight + timer + flow rate; optional auto-start on first pour | Weight, time, g/s |
| **Espresso** | Tare with cup+portafilter → auto-timer on first drip → stop on drip end; shows ratio live | Weight, time, ratio (e.g. 1:2.1) |
| **Dose** | Target-weight fill (beans in, e.g. 18.0 g) with ±tolerance indicator; optional "done" beep | Target, delta |
| **Recipe (guided)** | Step list: target cumulative weight and time per step, with flow cue | Step N/M, target, progress bar |
| **Ratio / Brew calc** | Enter dose, scale computes target water; shows water remaining | Target vs. actual |
| **Practice (flow)** | Alert when pour is outside a target g/s band | Flow bar |
| **Settings / Calibrate** | Calibration, auto-off, units, BLE pairing, auto-start toggle | Menu |

Dual display (weight + time) is the default layout in all timed modes.

## Mode switching with few buttons
Long-press cycles modes; short-press = tare/start-stop; see [[UI and Buttons]].

## Per-method support: yes, as recipes
Reason: V60, Kalita, Chemex, and even Aeropress share the same primitive — *"reach cumulative weight W by time T"* — differing only in the numbers. A recipe step list covers all, plus French press (steep timer) and espresso (ratio target). Dedicated methods only need **presets** (name, dose, ratio, steps), not new firmware modes.

Exceptions that deserve slight mode logic:
- **Espresso**: auto-start from first drip, stop on flow ≈ 0; target ratio shown.
- **AeroPress inverted / immersion**: the weight stays flat during steep; the timer must run without flow. Recipe steps need a `wait` type.
