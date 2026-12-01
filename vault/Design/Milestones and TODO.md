---
tags: [plan, todo]
status: active
---
# Milestones and TODO

The master plan. We work **in order**, and a milestone is done only when its **exit criteria** pass. Each milestone lists tasks, outputs (what lands in the repo or vault), and exit criteria.

Locked decisions (see [[Roadmap and Open Questions]]): ESP-IDF via PlatformIO with NimBLE, XIAO ESP32-C6, HX711 + 5 kg bar cell, SSD1306 OLED, 2 buttons, TP4056 Type-C protection board into XIAO BAT pads, Expo app, Ender 3 printing (PLA/PETG), pet protocol designed together.

Legend: `[ ]` todo, `[x]` done. Items marked **(verify)** are unconfirmed facts to check on the bench.

```
M0 Foundation ─► M1 Bench electronics ─► M2 Signal chain ─► M3 Standalone UI
                                                               │
                         M7 Enclosure ◄─ M6 Pet ◄─ M5 App ◄─ M4 BLE core
                              │
                         M8 Polish & release
```
M7 starts only after M3 (electronics final). M5 and M6 can overlap after M4.

---

## M0 — Foundation and decisions
**Goal:** repo and docs ready, nothing ambiguous.
- [x] Research vault: features, modes, recipes, algorithms, BLE, hardware ([[00 Home]])
- [x] Choose stack: ESP-IDF + PlatformIO, Expo, 2 buttons, separate charge board
- [ ] Create repo layout: `firmware/`, `app/` (Expo), `docs/`, `cad/`, `vault/`
- [ ] Initialise git, `.gitignore`, license choice
- [ ] Define the units and coding conventions (grams as int32 centigrams, timestamps in ms)
- [ ] Decide naming: project name, BLE device name prefix

**Outputs:** repo skeleton, README with goals, conventions note in vault.
**Exit:** `pio run` builds an empty ESP-IDF project for the XIAO C6 **(verify PlatformIO board support for XIAO ESP32-C6; may need a custom board JSON or pioarduino/espidf platform)**.

---

## M1 — Bench electronics
**Goal:** every part works individually on a breadboard, powered from USB (no cell yet).
- [ ] Inspect parts: confirm TP4056 board has protection IC; confirm HX711 board RATE pin wiring; measure the real load cell with calipers (feeds [[Enclosure and Mounting]])
- [ ] Pin map for XIAO C6: I²C for OLED, HX711 DOUT/SCK, 2 buttons (RTC-capable GPIOs for wake), optional battery-sense ADC **(verify pins and ADC channels)**
- [ ] Wiring diagram (draw it, store in `docs/`)
- [ ] Firmware smoke tests: blink, OLED text, button read, HX711 raw read
- [ ] Mod HX711 board for 80 SPS (lift RATE pin from GND, tie to VCC) and confirm the sample rate
- [ ] Wire the load cell on a temporary clamp (G-clamp or bolted to a board, platform on top)

**Outputs:** wiring diagram, pin map table, smoke test firmware, notes on what was found per part.
**Exit:** OLED shows live raw HX711 counts changing as you press the cell; sample rate measured ≈ 80 Hz.

---

## M2 — Signal chain (accuracy)
**Goal:** a trustworthy weight number. See [[Core Algorithms]].
- [ ] HX711 driver task (data-ready interrupt or poll, queue to processing task)
- [ ] Two-point calibration routine, stored in NVS (use a known mass: coins/water bottle with kitchen-scale reference, or a calibration weight)
- [ ] Filter pipeline: median, adaptive smoothing, display hysteresis
- [ ] Stability detector and zero tracking
- [ ] Tare (manual and auto)
- [ ] Flow-rate estimator (sliding regression)
- [ ] Noise, drift and repeatability tests: log 10 min empty, 10 min loaded, repeated 100 g and 500 g placements, temperature warm-up
- [ ] Record results in a vault note (noise in g, drift per minute, repeatability)

**Outputs:** `scale_core` component (driver, calibration, filters), test logs, `Signal Chain Results` note.
**Exit targets (adjust after measuring):** noise ≲ ±0.1 g at rest, drift ≲ 0.1 g per 5 min after warm-up, 500 g reads within ±0.5 g after calibration, response to a 20 g step settles in under ~0.5 s. If a 5 kg cell can't hit 0.1 g, decide: accept 0.2 g, or reconsider cell/ADC.

---

## M3 — Standalone scale (no BLE)
**Goal:** a usable scale on the bench with the buttons and OLED. See [[Scale Modes]], [[UI and Buttons]].
- [ ] UI framework: screens, status bar (battery, BT icon), fonts for big digits
- [ ] Button handling: debounce, short/long press, events
- [ ] Modes: Weigh, Pour-over (weight, time, flow), Espresso (auto-tare, auto-start/stop, ratio)
- [ ] Timer: start, stop, resume, reset; auto-start with the reliable rule from [[Core Algorithms]]
- [ ] Settings: calibration entry, auto-off time, auto-start toggle, units, display brightness
- [ ] Mode: Dose (target fill) and Recipe (guided, built-in presets from [[Brew Methods and Recipes]])
- [ ] Recipe engine with step types pour/wait/cue, tested with simulated weight input
- [ ] Power management: OLED dim, sleep on idle, wake on button, HX711 power-down
- [ ] Battery gauge (divider + ADC, discharge-curve lookup) **(verify XIAO battery sense)**
- [ ] Brew logging in RAM (weight, flow, time) and end-of-brew summary

**Outputs:** firmware v0.1 (standalone), screenshots/photos of each screen, recipe engine unit tests (host-side).
**Exit:** make a real V60 4:6 brew and an espresso shot using only the buttons and OLED; no crashes over a day of idle/wake cycles.

---

## M4 — BLE core (scale as GATT peripheral)
**Goal:** a documented, stable protocol. See [[BLE Design]].
- [ ] Write the protocol spec (UUIDs, characteristic layouts, byte formats, versioning, commands) as a vault note and `docs/protocol.md`
- [ ] NimBLE setup: advertising, multiple connections (target ≥ 2, **verify limit and RAM**), security/bonding
- [ ] Services: live weight/flow/time notify, state, command write, battery service, brew summary
- [ ] Command handling: tare, start/stop/reset, mode select, recipe select, calibrate
- [ ] Recipe transfer (chunked write) and storage in NVS/flash
- [ ] Test with a generic BLE tool (nRF Connect): notifications at 10–20 Hz, commands work
- [ ] Measure BLE current draw and latency; tune connection interval
- [ ] Decide on Decent Scale compatibility layer (phase later, optional)

**Outputs:** protocol spec, firmware v0.2, test checklist with results, power numbers.
**Exit:** two phones (or a phone and a laptop) connect simultaneously; weight updates smoothly at ≥10 Hz; commands tare/start/stop work; reconnect after drop works.

---

## M5 — Expo phone app
**Goal:** live view, control, recipes and history.
- [ ] Expo project (development build, not Expo Go), BLE library chosen and set up (`react-native-ble-plx` or alternative, **verify**)
- [ ] Scan, connect, auto-reconnect, bonding
- [ ] Live screen: weight, time, flow, graph
- [ ] Controls: tare, start/stop/reset, mode select
- [ ] Recipe editor and push to scale; built-in recipe library
- [ ] Brew history: store brews locally, show weight/flow curves, notes, bean/grinder fields
- [ ] Scale settings: calibration help, auto-off, units
- [ ] Test on iOS and Android (iOS needs an Apple developer account for device builds, **verify**)

**Outputs:** app v0.1, screenshots, build instructions.
**Exit:** do a full guided brew from the phone and see the saved curve afterwards, on both platforms.

---

## M6 — Desktop pet integration
**Goal:** pet shows scale stats and reacts. Pet firmware doesn't exist yet, so we define both sides.
- [ ] Define the pet's role: BLE central subscribing to State + Timer/Flow only (read-only by default)
- [ ] Define reactions (e.g. brew started, flow too fast, target reached, brew finished, low battery)
- [ ] Pet-side BLE client firmware (XIAO C6, NimBLE central) with reconnect
- [ ] Test running phone and pet connected simultaneously
- [ ] Optional: pet displays brew summary

**Outputs:** pet protocol subset note, pet client component, demo video/photos.
**Exit:** brew with phone and pet both connected for a whole brew without drops.

---

## M7 — Enclosure and load cell mount (3D print)
**Goal:** a finished physical scale. Detail in [[Enclosure and Mounting]]. **Starts after M3 so board sizes are final.**
- [ ] Measure all parts with calipers (cell, boards, holder, OLED, buttons, USB-C port)
- [ ] CAD tool decision (Fusion/FreeCAD/OpenSCAD/CadQuery), parametric file in `cad/`
- [ ] Print the cell mount first (PETG): fixed block with spacers, platform interface, overload stops; test weighing on it
- [ ] Layout electronics and battery: antenna clearance, heat, access to charge port and battery
- [ ] Platform: flat, stiff, drip tray, rubber feet
- [ ] Print iterations: fit test with M4 hardware, OLED window, button access
- [ ] Re-calibrate on the final mount; creep and drift test with 500 g for 10 minutes
- [ ] Add the 18650 and TP4056, run battery and charge tests (final assembly power path, see [[Hardware and Power]])

**Outputs:** CAD files, STL/3MF, print settings notes, assembly guide with photos.
**Exit:** assembled scale passes the M2 accuracy tests and an M3 brew on its own battery.

---

## M8 — Polish, docs and release
- [ ] Battery life test and tuned sleep timings
- [ ] OTA update path (Wi-Fi OTA or BLE DFU) **(decide)**
- [ ] Fix list from a week of real use
- [ ] Write final docs: build guide, BOM, wiring, firmware flashing, app install
- [ ] Optional: Decent-compatible service for third-party apps; web client; more recipes
- [ ] Optional: open-source release (license, repo cleanup)

**Outputs:** v1.0 firmware and app, final docs, BOM.

---

## Risks to watch
| Risk | Mitigation |
|---|---|
| 5 kg cell too noisy for 0.1 g | Decide at M2 whether to accept 0.2 g or change the cell/ADC |
| PlatformIO support for ESP32-C6 | Check at M0; fallback is plain ESP-IDF tooling |
| Printed mount creeps/drifts | PETG, stiff geometry, test at M7 |
| NimBLE multi-connection RAM/limits | Verify in M4 early |
| TP4056 charging while loaded | Document charge-while-off use |

## Working rules
- Tick tasks here as we go, write bench results into notes, and link them from [[00 Home]].
- No new milestone starts before the previous exit criteria are met, unless noted as overlapping.
