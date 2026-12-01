---
tags: [design, ui]
---
# UI and Buttons

## Buttons (works without BT)
Minimum 2, comfortable 3.
| Button | Short | Long |
|---|---|---|
| **A (Tare/Go)** | Tare when idle; start/stop timer when running | Reset timer |
| **B (Mode)** | Next mode / next recipe | Open settings |
| **C (optional, Menu/Back)** | Select / confirm | Back / sleep |

With only two buttons: A short = tare/start, A long = reset; B short = cycle mode, B long = settings.

## 128×64 layouts
- **Weigh**: large weight (~32 px digits), unit + battery icon + BT icon on a status row.
- **Pour-over**: weight (large) / time (medium) / flow g/s (small) + flow bar.
- **Espresso**: weight, time, live ratio `1:2.1`.
- **Recipe**: `Step 3/5  → 180 g @1:30`, progress bar toward target, flow cue arrow ▲▼ for too fast/slow.
- **Dose**: target, current, ±delta, check mark on hit.
- Status bar icons: BT (none/advertising/connected), battery (% and charging), auto-start on/off.
- Feedback: no buzzer (decision D8). Step changes and targets are shown on the OLED (inverted flash, progress bar) and in the app.

## OLED care
Burn-in on OLED is real for static status rows: dim after idle, shift or blank the status bar, sleep display before the MCU.

## Stats over BT
Live: weight, flow, time, step. End-of-brew: yield, ratio, duration, avg/peak flow, plus weight-vs-time curve for plotting. See [[BLE Design]].
