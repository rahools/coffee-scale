---
tags: [research]
---
# Scale Feature Landscape

## What commercial scales offer
| Feature | Seen in | Worth building? |
|---|---|---|
| 0.1 g resolution, ~2 kg capacity | all | **Yes** (baseline; 0.01 g only with a small-range cell) |
| Fast response (<~100 ms perceived) | Acaia, Timemore | **Yes** — HX711 at 80 Hz |
| Timer with start/stop/reset | all | **Yes** |
| **Auto-start timer** (starts when weight/flow detected) | Acaia Pearl "Pour-Over Auto-Start", Timemore Nano/Basic 2 | **Yes**, but make it toggleable; reviewers disagree on its value ([Coffee Chronicler via search](https://coffeechronicler.com/best-digital-scales-for-coffee/)) |
| **Flow rate display** (g/s) | Acaia Pearl, Timemore Basic 2 | **Yes** — the signature feature for pour-over |
| Flow-rate practice mode (alerts if too fast/slow) | Timemore Black Mirror ([Tom's Guide](https://tomsguide.com/best-picks/best-coffee-scales)) | Yes, natural fit for guided recipes |
| Espresso mode (auto-tare on cup, auto-timer on first drip) | Acaia, Timemore | **Yes** |
| Portafilter mode (tare-aware dose) | Acaia | Maybe — dose mode covers it |
| Dual display (weight + time/flow) | Acaia | Yes — natural on 128×64 |
| Guided recipes / Brewguide | Acaia app | **Yes** — via phone app and on-device presets |
| Countdown timer | Acaia | Easy win |
| Sound options (beep, voice) | Acaia | Buzzer optional; helpful for pour cues |
| Auto-off / low-power | all | **Must** (battery) |
| Water-resistant surface | Timemore, Acaia | Mechanical, not firmware |
| Battery gauge | all | **Yes** |
| App with brew logging & graphs | Acaia, Beanconqueror (3rd-party) | **Yes** — your stats-over-BT goal |

Sources: Acaia Pearl Model S listing ([acaia.co](https://acaia.co/products/pearl-model-s)), [Tom's Guide](https://tomsguide.com/best-picks/best-coffee-scales), [Gear Patrol](https://www.gearpatrol.com/?p=16838), [Roasty](https://www.roastycoffee.com/timemore-black-mirror-nano-scale-review).

## Pain points reviewers flag (design opportunities)
- Auto-start is off by default and fiddly to enable; **no timer resume** after stop (Gear Patrol on Acaia Pearl).
- Auto-start can mis-trigger (bumping the scale, placing a kettle) → need a **settle + threshold** rule, see [[Core Algorithms]].
- Drift and slow settling at low battery/temperature.
- Closed ecosystems → emulate an open, documented protocol ([[BLE Design]]).

## Differentiators for this build
1. Talks to **both** a phone and the desktop pet simultaneously.
2. Open recipe format; recipes editable on phone, stored on device.
3. Per-brew stats (TDS-free: yield, ratio, flow curve, total time) streamed live.
