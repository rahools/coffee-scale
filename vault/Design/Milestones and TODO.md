---
tags: [plan]
status: active
version: 2
updated: 2026-12-01
---
# Roadmap v2

**How this works:** this note holds the *why*, the *outputs* and the *exit criteria* for each milestone. **Tasks live only on [[Roadmap Board]]** (Kanban), so there is one source of truth for to-dos. A milestone is done when its exit criteria pass, not when its cards run out. Decisions are logged in [[Roadmap and Open Questions|Decision Log]].

```
Spikes (de-risk) ─┐
M0 Foundation ─► M1 Bench bring-up ─► M2 Signal chain ─► M3 Core scale ─► M4 BLE v1 ─► M5 Expo app ─► M6 Daily-driver build
                                                                                                        ══ v0.5 MVP ══
                                                     M7 Guided brewing ─► M8 Pet client ─► M9 Release
```
M6's hardware work (protoboard, CAD, printing) can start once M3 freezes the electronics, in parallel with M4 and M5. Spike S6 (Android BLE dev build) runs early.

**MVP (v0.5, decision D2):** a standalone scale in its printed enclosure on battery, with our Expo app on Android for live view, control and history, and Beanconqueror support via the Decent protocol.

---

## Plan review: what was wrong with v1

| # | Problem in v1 | Fix in v2 |
|---|---|---|
| 1 | **Risk was back-loaded.** Deep-sleep current was only checked in M3, phone build logistics in the app milestone and print creep at the very end, though each could force a redesign. | A **Spikes** lane: short experiments that answer go/no-go questions before we build on them. |
| 2 | **0.1 g was assumed, not budgeted.** The noise maths says it is borderline with a 5 kg cell (below). | Spike S2 measures it on day one. M2 has a numeric target and a go/no-go decision. A cheap 2 kg cell is suggested as a hedge (D10). |
| 3 | **Accuracy tested on a G-clamp.** The mount affects readings as much as the electronics, so a G-clamp test proves little. | Print a simple PETG **test rig** in M1. The final enclosure still waits for frozen electronics. |
| 4 | **Breadboard to final build was never planned.** Breadboard contacts add noise and intermittent faults. | Solder the cell → HX711 leads early. Add a soldered **protoboard carrier** step in M6. |
| 5 | **Pin budget not checked.** Verified: only GPIO0–2 (D0–D2) on the XIAO C6 are low-power pins, usable for deep-sleep wake *and* ADC ([RIOT docs](https://doc.riot-os.org/boards/seeedstudio-xiao-esp32c6), [Seeed wiki](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started)). Battery sense, the wake button and HX711 power-down all compete for those 3 pins. | Pin map is decision D6 (see [[Hardware and Power]]). |
| 6 | **Deep-sleep leakage ignored.** If the HX711 clock line (SCK) drops low during sleep, the HX711 wakes and draws ~1.5 mA, which would ruin standby time. | Spike S3 measures standby current. SCK goes on a pin that can be held high in sleep. |
| 7 | **M3 was overloaded** with UI, all modes, recipes, power, battery and logging. Recipes came before BLE, so their format would have been designed twice. | M3 is **core scale only**. Recipes move to M7, after the protocol defines the shared data model. |
| 8 | **Nobody owned brew state.** Unclear whether the phone or the scale runs a recipe or timer. | D1: **the scale owns the brew session**; phone and pet are views and remotes. One implementation; standalone and pet work without the phone. |
| 9 | **No testing strategy.** Auto-start and filter tuning by hand on real coffee is slow and unrepeatable. | Algorithms live in a pure-C component with no ESP-IDF dependencies, unit-tested on the laptop by **replaying recorded load-cell traces**. CI runs the tests and the firmware build. |
| 10 | **No phone app until late.** Verified: Beanconqueror supports the Decent Scale protocol and lists DIY Decent clones ([Beanconqueror devices](https://beanconqueror.gitbook.io/beanconqueror/devices/compatible-devices)). Decent publishes its API ([Decent Scale API](https://decentespresso.com/decentscale_api)). | Decent-compatible BLE goes into **M4** (D3). It gives a working phone app and a known-good test client before our Expo app exists. |
| 11 | **Phone build logistics unknown.** BLE needs an Expo dev build, and iOS signing adds cost and friction. | D4: **Android only**, which removes the Apple signing question. Spike S6 proves the Android BLE dev build early. iOS sits in the Later backlog. |
| 12 | **Pet scope creep.** v1 put pet animations and reactions inside this project. | This repo delivers the protocol, a reusable BLE client component and a demo. Pet behaviour lives in the pet's own repo. |
| 13 | **Missing physical needs**: reference weights for calibration, a µA-capable meter, screws, connectors. | A **Shopping** lane. |
| 14 | **Heat ignored.** A brewer full of 93 °C water sits on the platform for minutes. PLA softens around 55–60 °C, and load cells drift with temperature. | Hot-brew thermal test in M6. Platform in PETG or with an insulating top. |
| 15 | **Flashing with the cell fitted was unresolved.** XIAO USB + TP4056 USB at once means two chargers on one cell. | D5: no switch. **Never plug both USB ports at once.** A JST plug on the cell lead lets you isolate the cell, and the enclosure must keep it reachable. A bench check in M6 confirms flashing over XIAO USB with the cell connected is safe. |
| 16 | **Two buttons and number entry don't mix.** Typing a dose for ratio maths with 2 buttons is painful. | Espresso and brew flows **capture the dose by weighing the beans first**, so no number entry is needed on the device. |
| 17 | **No MVP.** Everything had to finish before the scale was useful. | **v0.5 cut line after M6** (D2): scale + enclosure + battery + our Android app + Beanconqueror support. Recipes, pet and polish follow. |

### Noise budget (estimate, verify in S2)
- Cell output ~1 mV/V (typical for these bar cells; read the label or datasheet of yours). HX711 board excitation ≈ 3.2 V when run from 3.3 V, so the full 5 kg ≈ 3.2 mV, about **0.64 µV per gram**.
- HX711 input noise (gain 128): ~50 nV rms at 10 SPS and ~90 nV rms at 80 SPS (datasheet figures, **verify**). That is about **0.14 g rms per raw sample at 80 SPS**, roughly 0.9 g peak-to-peak.
- Averaging 16 samples (200 ms at 80 SPS) gives ≈ 0.035 g rms, which supports a steady 0.1 g display at rest with hysteresis, at the cost of ~200 ms lag. While pouring, the adaptive filter trades noise for speed.
- **Conclusion:** 0.1 g display is feasible but tight. A 2 kg cell gives 2.5× more signal per gram. If S2 measures much worse than this, the cause is usually wiring, supply or mount, not the HX711.

## Accuracy targets (D7)
Display resolution is **0.1 g** everywhere. **Must** is the minimum to ship v0.5; missing it triggers a go/no-go decision. **Target** is the M2 exit. **Stretch** is nice to have. Measured with `tools/metrics.py` on the test rig (M2) and again in the enclosure (M6), using class M1/F2 reference weights.

| Metric | How measured | Must | Target | Stretch |
|---|---|---|---|---|
| Noise at rest (filtered, rms) | 60 s, empty and with 500 g | ≤ 0.10 g | ≤ 0.05 g | ≤ 0.03 g |
| Last-digit flicker at rest | flips of the displayed value in 60 s | ≤ 3 | 0 | 0 |
| Accuracy, 0–500 g | 100 / 200 / 500 g weights | ±0.5 g | ±0.2 g | ±0.1 g |
| Accuracy, 0.5–3 kg | stacked weights | ±0.2 % of reading | ±0.1 % | ±0.05 % |
| Repeatability | 100 g placed 10×, max − min | ≤ 0.3 g | ≤ 0.1 g | ≤ 0.05 g |
| Drift under load | 500 g for 5 min, after 2 min warm-up | ≤ 0.3 g | ≤ 0.1 g | ≤ 0.05 g |
| Return to zero | after removing 500 g | ±0.2 g | ±0.1 g | ±0.05 g |
| Step settle | 20 g placed → within 0.1 g of final | ≤ 1.0 s | ≤ 0.5 s | ≤ 0.3 s |
| Lag while pouring | filtered vs. offline fit of the raw trace, ~5 g/s pour | ≤ 0.5 s | ≤ 0.3 s | ≤ 0.2 s |
| Flow-rate error | vs. offline fit of the raw trace, steady pour | ±1.0 g/s | ±0.5 g/s | ±0.2 g/s |
| Hot-brew zero drift (M6) | after 4 min with 93 °C water on the platform | ≤ 0.5 g | ≤ 0.3 g | ≤ 0.1 g |
| Usable capacity | brewer + server + water | 3 kg | 3 kg | 5 kg |

**Why these numbers:** the Target noise (0.05 g) is about 1.5× the 0.035 g estimate above, which leaves margin for real-world wiring and mount noise. While pouring, the filter trades noise for speed, so the display may jitter by up to ±0.2 g; that is acceptable because the weight is changing anyway. Lag and flow error matter more than absolute noise during a pour. Accuracy above 500 g is given as a percentage because calibration slope error grows with load.

---

## M0 — Foundation
**Goal:** a repo where firmware builds and tests run automatically, before any feature code.
**Outputs:** repo layout (`firmware/`, `app/`, `tools/`, `data/traces/`, `docs/`, `cad/`, `vault/`). PlatformIO + ESP-IDF project for `seeed_xiao_esp32c6` with an **OTA-capable partition table from day one**. Component split: `scale_core` (pure C, host-testable), `drivers`, `ui`, `ble`, `main`. Host test env (`pio test -e native`). GitHub Actions CI. Conventions note.
**Exit:** CI is green on push (firmware build + a host test), and the XIAO C6 runs a blink/log from our build.
**Gated by:** S1 (toolchain).

## M1 — Bench bring-up
**Goal:** every part proven on the bench, plus the tools to measure them.
**Outputs:** parts inspection notes; pin map + wiring diagram in `docs/`; HX711 modded to 80 SPS; printed PETG test rig; smoke-test firmware (OLED, buttons, raw HX711); `tools/capture.py` (serial CSV → file + plot); first **trace library** in `data/traces/` (empty, placements, slow/fast pour, bump, kettle placed, cup removed).
**Exit:** OLED shows live raw counts at ~80 Hz on the rig; traces recorded; S2 and S3 answered.

## M2 — Signal chain
**Goal:** a weight number you can trust. See [[Core Algorithms]].
**Outputs:** HX711 driver that BLE interrupts can't corrupt; two-point calibration in NVS plus a linearity check; filter → stability → zero-tracking → tare → flow → auto-start/stop, all in `scale_core` with trace-replay tests; metrics script; a `Signal Chain Results` note.
**Exit:** every metric meets the **Target** column of [[#Accuracy targets (D7)]] (except hot-brew, which is tested in M6), and auto-start fires on every recorded pour trace and never on the bump or kettle traces. If any metric misses **Must**, **record a go/no-go decision**: accept it, switch to a 2 kg cell (D10), or change the ADC.

## M3 — Core scale (standalone)
**Goal:** the scale you'd actually use, with no phone. See [[Scale Modes]], [[UI and Buttons]].
**Scope:** Weigh; Pour-over (weight, time, flow, auto-start); Espresso (weigh dose → place cup → auto-tare → auto-start/stop → live ratio). Settings, sleep/wake, battery gauge, and a brew session with a RAM log and summary screen. **Not in scope:** recipes, dose mode.
**Outputs:** firmware v0.3; photos of each screen; standby-current measurement.
**Exit:** a real V60 and a real espresso made with buttons only; a 24 h idle/wake soak without crash or drift; standby current measured and noted.

## M4 — BLE v1
**Goal:** a stable, documented protocol, plus Beanconqueror support. See [[BLE Design]].
**Outputs:** `docs/protocol.md` v1 (custom service with live data, state, commands, brew summary and the 0x180F battery service, plus framing and versioning); NimBLE peripheral handling 2+ connections; a Decent-compatible service; a `bleak` (Python) test client in `tools/`; power and noise measurements while streaming.
**Exit:** Beanconqueror logs a full brew; phone + laptop are connected at once with ≥ 10 Hz smooth updates; reconnect after a dropped link works; HX711 noise is unchanged while streaming.

## M5 — Expo app (Android)
**Goal:** our own app for live view, control and history. Recipes come in M7.
**Outputs:** Android dev-build app: scan/connect/reconnect/bonding, live view + weight/flow graph, controls and mode select, brew history with curves and notes, CSV export, settings and a calibration wizard.
**Exit:** a full brew controlled and logged from the Android app; history survives an app restart.
**Gated by:** S6.

## M6 — Daily-driver build → **v0.5 (MVP)**
**Goal:** a finished object on the counter. See [[Enclosure and Mounting]].
**Outputs:** soldered protoboard carrier; battery holder + TP4056 + JST on the cell lead; parametric CAD in `cad/`; PETG mount with overload stops; enclosure with OLED window, 2 buttons, TP4056 USB-C, **XIAO USB access**, a **reachable battery JST**, and vents; a print-settings note; an assembly guide.
**Exit:** M2 metrics still meet Target inside the enclosure; the hot-brew test meets Target (zero drift ≤ 0.3 g after a 4-min 93 °C brew) with no platform deformation; a week of daily use on battery with the app. **Tag v0.5.**

## M7 — Guided brewing
**Goal:** recipes, run by the scale and edited in the app. See [[Brew Methods and Recipes]].
**Outputs:** recipe/brew-session data model in the protocol spec (shared by firmware, app and pet); host-tested recipe engine (pour / wait / cue steps); 5 built-in presets; recipe screens; chunked recipe transfer + storage; app recipe library/editor/push; Dose mode.
**Exit:** a guided 4:6 V60 completes with step prompts on the OLED alone; a recipe made in the app runs on the scale.

## M8 — Pet client
**Goal:** the pet can follow brews. Pet behaviour belongs to the pet repo.
**Outputs:** a reusable NimBLE central component (subscribe, reconnect); an event list (brew_started, flow_high/low, step_reached, target_reached, brew_done, battery_low); a demo on a bare XIAO C6.
**Exit:** pet + phone connected through a full brew with no drops.

## M9 — Polish and release
**Outputs:** OTA updates; a measured battery-life figure and tuned timeouts; build guide, BOM, wiring, flashing and app docs; licence files for CAD and docs; backlog review (practice mode, countdown, ratio calculator, oz units, web client, iOS build).
**Exit:** v1.0 tag; someone else could build one from the docs.

---

## Spikes (time-boxed, do first)
| ID | Question | Gates |
|---|---|---|
| S1 | Does ESP-IDF via PlatformIO build and flash `seeed_xiao_esp32c6`? The board ID is in PlatformIO docs ([docs](https://docs.platformio.org/en/stable/boards/espressif32/seeed_xiao_esp32c6.html)); some users hit "unknown board", and the pioarduino fork is the fallback ([forum](https://community.platformio.org/t/how-to-flash-xiao-seeed-esp32-c6/44742)). | M0 | **Result (2026-12-01): build PASS** with `espressif32@6.12.0` (official platform, no fork needed). Gotcha: PlatformIO needs Python <=3.14, see `docs/conventions.md`. Flash not yet tested (no board connected).
| S2 | Real noise of the 5 kg cell + HX711 at 80 SPS on the rig, with BLE on and off. | M2 targets |
| S3 | Standby current: XIAO deep sleep (~15 µA per Seeed) + HX711 powered down + OLED off + divider + TP4056/DW01. | M3 power design |
| S4 | Does the HX711 read stay clean while BLE is busy (single-core C6)? | M2 driver |
| S5 | NimBLE with 2–3 simultaneous connections: RAM headroom. | M4 |
| S6 | Expo Android dev build with a BLE scan on your phone. | M5 |
| S7 | Beanconqueror connects to a minimal Decent-emulating firmware. | M4 |
| S8 | PETG rig creep: 500 g for 1 h, drift measured. | M6 mount design |

## Risks
| Risk | Watch | Mitigation |
|---|---|---|
| 5 kg cell can't hold 0.1 g | S2 | Accept 0.2 g, swap to a 2 kg cell, or use a better ADC (ADS1232) |
| HX711 reads corrupted by interrupts | S4 | Critical section during the 25-bit read, or clock it from a peripheral |
| Standby drain from HX711/OLED | S3 | Hold SCK high on an LP pin; switch OLED power if needed |
| PlatformIO lag on C6 | S1 | pioarduino platform, or plain ESP-IDF CLI |
| Printed mount creeps | S8 | PETG, short thick load path, metal inserts |
| Heat from brewer | M6 test | PETG/insulated top, warm-up and re-zero logic |
| Both USB ports plugged with the cell fitted | M6 bench check | Rule + reachable JST; label the ports on the enclosure |
| App in MVP makes v0.5 big | M5 scope | Keep M5 to live view, control, history; recipes in M7; Beanconqueror covers the gap meanwhile |
