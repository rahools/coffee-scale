---

kanban-plugin: board

---

## Decisions — needs you



## In progress

- [ ] S1 flash half: deferred by owner. They will say when to flash; then we fix whatever breaks #spike #fw


## Spikes — de-risk first

- [ ] S2 Noise: raw 80 SPS on the PETG rig, empty and 500 g, BLE on/off → rms in grams · gates M2 targets #spike #hw
- [ ] S3 Standby current: deep sleep + HX711 off + OLED off + divider + TP4056 → µA · gates M3 power #spike #hw
- [ ] S4 HX711 reads stay clean under BLE load (single-core C6) · gates M2 driver #spike #fw
- [ ] S5 NimBLE with 2–3 simultaneous connections: RAM headroom · gates M4 #spike #ble
- [ ] S6 Expo Android dev build + BLE scan on your phone · gates M5 #spike #app
- [ ] S7 Beanconqueror connects to a minimal Decent-emulating firmware · gates M4 #spike #ble
- [ ] S8 PETG rig creep: 500 g for 1 h, drift logged · gates M6 mount #spike #mech


## Shopping

- [ ] Calibration weights: 100 g + 200 g + 500 g (class M1 or F2) #buy
- [ ] Multimeter with a µA range (or a USB power profiler), if not owned #buy
- [ ] Digital calipers, if not owned #buy
- [ ] M4 screws (10/16/20 mm), nuts, washers; M2/M2.5 for boards; M4 heat-set inserts #buy
- [ ] Protoboard, JST-PH 2-pin pairs (battery lead), silicone wire, heat-shrink #buy
- [ ] Rubber feet; silicone or cork top mat #buy
- [ ] 2 kg bar load cell — later, only if S2 misses the Must noise target (D10) #buy


## M0 Foundation

- [ ] Component skeleton: drivers · ui · ble (scale_core and main exist; add each with its first code) #M0 #fw
- [ ] EXIT: XIAO runs blink/log from our build. CI is green; flash test deferred by owner until they call it, then a bug-fix pass #M0 #exit


## M1 Bench bring-up

- [ ] Inspect parts: TP4056 has DW01 + 8205? HX711 RATE wiring? Cell label (mV/V)? #M1 #hw
- [ ] Measure the load cell with calipers → [[Enclosure and Mounting]] #M1 #mech
- [ ] Pin map + wiring diagram in docs/ (per D6) #M1 #hw #docs
- [ ] Solder short twisted cell → HX711 leads; breadboard the rest #M1 #hw
- [ ] Mod HX711 to 80 SPS (RATE → VCC) and confirm the rate in logs #M1 #hw
- [ ] Print PETG test rig: base, spacer, platform, 2 × M4 each end #M1 #mech
- [ ] Smoke tests: OLED text, buttons, raw HX711 counts on the OLED #M1 #fw
- [ ] Trace library: empty 10 min, 100/500 g, slow + fast pour, bump, kettle, cup removed → data/traces/ #M1 #test
- [ ] EXIT: live counts at ~80 Hz on the rig, traces recorded, S2 + S3 answered #M1 #exit


## M2 Signal chain

- [ ] Calibration linearity check at 100/200/500/1000 g on the real cell (the two-point flow + NVS exist) #M2 #fw
- [ ] Trace-replay host tests: add a CSV replay helper and re-tune on REAL traces (synthetic scenarios already pass) #M2 #test
- [ ] Update [[Signal Chain Results]] with real-trace numbers (first version written, synthetic only) #M2 #docs
- [ ] EXIT: targets met, or a go/no-go decision recorded (see [[Milestones and TODO]]) #M2 #exit


## M3 Core scale

- [ ] Summary screen after a brew (session + RAM log exist; DONE state shows the final reading) #M3 #fw
- [ ] EXIT: V60 + espresso with buttons only, 24 h soak, standby µA logged #M3 #exit


## M4 BLE v1

- [ ] First light on the board: advertises, connects from nRF Connect, Live at 10 Hz, commands work, state/summary/battery read #M4 #ble #hw
- [ ] `tools/ble_client.py selftest` passes against the board (rate, no dropped frames, rejected bad commands, summary, reconnect) #M4 #test
- [ ] 2 links at once (phone + laptop) each at ≥ 10 Hz; HX711 stays clean while streaming (S4, S5) #M4 #ble #hw
- [ ] Beanconqueror finds the scale, shows weight, tares and logs a brew; check whether it needs the exact name "Decent Scale" (S7) #M4 #ble #hw
- [ ] Pairing window: a PAIR item in the menu, so only a phone you chose can bond (now any nearby phone can) #M4 #ble #fw
- [ ] Measure current draw and HX711 noise while streaming #M4 #hw
- [ ] EXIT: Beanconqueror logs a brew, 2 clients at ≥ 10 Hz, reconnect works #M4 #exit


## M5 Expo app (Android)

- [ ] Development build on the Android phone: `npx expo run:android` compiles with ble-plx and starts (S6; needs ~5 GB free disk, the dev Mac has 2.4 GB) #M5 #app #spike
- [ ] Look at every screen on the phone: Scale, History, Brew detail, Settings, light and dark (only typechecked, bundled and logic-tested so far) #M5 #app
- [ ] Real radio: scan finds the scale, connect, first command pairs, reconnect after walking away, battery of permissions on Android 12+ #M5 #app #hw
- [ ] Calibration wizard in the app: needs calibrate commands in protocol v1.1 (today: calibrate from the scale's menu) #M5 #app #ble
- [ ] App icon and splash (placeholder Expo ones now) #M5 #app
- [ ] EXIT: a full brew controlled and logged from the Android app #M5 #exit


## M6 Daily-driver build (v0.5)

- [ ] Protoboard carrier: XIAO, HX711, JST connectors #M6 #hw
- [ ] Battery: holder + TP4056 + JST on the cell lead; polarity marks; check charge heat #M6 #hw
- [ ] Bench check: flashing over XIAO USB with the cell connected (XIAO charger through the DW01) #M6 #hw #test
- [ ] Measure every part; choose a CAD tool; parametric model in cad/ #M6 #mech
- [ ] Mount + platform in PETG, overload stops, cable strain relief #M6 #mech
- [ ] Enclosure: OLED window, 2 buttons, TP4056 USB-C, XIAO USB access, vents #M6 #mech
- [ ] Enclosure: battery JST reachable without tools (no switch, per D5) #M6 #mech
- [ ] Print-settings note (Ender 3, PLA/PETG, tolerances) #M6 #docs
- [ ] Hot-brew test: 93 °C water for 4 min, zero drift + deformation #M6 #test
- [ ] Re-calibrate in the enclosure; rerun M2 metrics #M6 #test
- [ ] One week of daily use with the app; add issues to this board #M6
- [ ] EXIT: tag v0.5 (MVP) #M6 #exit


## M7 Guided brewing

- [ ] Recipe/brew-session model in the protocol spec #M7 #docs
- [ ] Recipe engine (pour / wait / cue steps), host-tested #M7 #fw #test
- [ ] Built-in presets: V60 4:6, V60 single pour, AeroPress, AeroPress inverted, Espresso 1:2 #M7 #fw
- [ ] Recipe screens: select, step view, flow cue #M7 #fw
- [ ] Recipe transfer over BLE (chunked) + flash storage #M7 #ble
- [ ] App: recipe library, editor, push to scale #M7 #app
- [ ] Dose mode (target fill) #M7 #fw
- [ ] EXIT: guided 4:6 on the OLED alone; a recipe made in the app runs on the scale #M7 #exit


## M8 Pet client

- [ ] NimBLE central component: subscribe, reconnect #M8 #ble
- [ ] Event list: brew_started, flow_high/low, step_reached, target_reached, brew_done, battery_low #M8 #docs
- [ ] Demo on a bare XIAO C6 (serial log / LED) #M8 #fw
- [ ] EXIT: pet + phone connected through a full brew, no drops #M8 #exit


## M9 Release & later

- [ ] OTA updates (Wi-Fi or BLE) #M9 #fw
- [ ] Battery-life measurement; tune sleep timeouts #M9 #test
- [ ] Docs: build guide, BOM, wiring, flashing, app install #M9 #docs
- [ ] Add licence files for cad/ (CERN-OHL-P-2.0) and docs (CC BY 4.0) when those folders have content (D9) #M9 #docs
- [ ] Public release: repo cleanup, README, make public #M9
- [ ] Later: flow practice mode #idea
- [ ] Later: countdown timer, ratio calculator, oz units #idea
- [ ] Later: Web Bluetooth client; iOS build of the app #idea
- [ ] EXIT: tag v1.0 #M9 #exit


## Done

**Complete**
- [x] M5 app written ahead of hardware: Expo SDK 58 + Router in `app/`; protocol codec tied to the C firmware by shared vectors; client with auto-reconnect and stale-link watchdog; real radio (react-native-ble-plx); demo scale; brew recorder, CSV export, history in AsyncStorage; Scale / History / Brew / Settings screens. 38 Jest tests, typecheck, expo-doctor and an Android JS bundle pass in CI. NOT run on a phone or emulator (no disk space for the native build). See app/README.md
- [x] M4 written ahead of hardware, host-tested (63 native tests, 17 tool tests incl. C vs Python byte checks), NOT run on a board: docs/protocol.md v1, `scale_proto` (frames, Decent codec, pacing), `scale_remote` (remote commands = button effects), NimBLE component (custom service, Decent 0xFFF0, Battery 0x180F, bonding, 3 links), app wiring, `tools/ble_client.py` (bleak). Flash 688 KB of 1.5 MB
- [x] M3 written ahead of hardware, host-tested (47 tests) but NOT run on a board: button driver, battery gauge, brew session with resume + log, 2-button menu, calibration flow, UI framework + screens (weigh, pour-over, espresso, menu, calibrate), SSD1306 + button + ADC + NVS drivers, app with deep sleep. Two firmware envs: xiao_c6 (the scale) and xiao_c6_stream (raw capture). See [[Bench Bring-up]]
- [x] Written ahead of hardware, UNTESTED on the board: HX711 driver (ISR timestamp, 25-pulse read, power up/down), M1 stream firmware (`D,seq,ts_us,raw` over USB), board_pins.h. Builds for the C6. Goes in the bug-fix pass after the flash test
- [x] tools: capture.py, replay (C, same chain as firmware), metrics.py (D7 grading), synth.py, end-to-end tests in CI
- [x] M2 core in pure C, host-tested on synthetic signals: median, adaptive smoothing, rest average, display hysteresis + zero snap, stability, tare + zero tracking, flow regression, auto-start/stop (ignores bump + kettle), chain wrapper. Noise 0.037 g rms. See [[Signal Chain Results]]
- [x] GitHub Actions: firmware build + host tests green on push (run 46678929248)
- [x] Repo layout: firmware/ app/ tools/ data/traces/ docs/ cad/
- [x] PlatformIO + ESP-IDF project, pinned espressif32@6.12.0 (builds clean, 10% flash)
- [x] OTA partition table: nvs, otadata, ota_0, ota_1 (1.5 MB each), storage
- [x] Host tests: pio test -e native, 7 Unity tests for scale_units pass
- [x] Conventions note: docs/conventions.md
- [x] Research vault: features, modes, recipes, algorithms, BLE, prior art
- [x] Stack chosen: ESP-IDF + PlatformIO, NimBLE, Expo, 2 buttons
- [x] Power path: protected TP4056 → XIAO BAT pads; cell fitted at assembly
- [x] Parts received (order #415917); load cell datasheet captured
- [x] Repo created and pushed to GitHub
- [x] Roadmap v1 reviewed and replaced by v2 + this board
- [x] D2 MVP (v0.5) includes our Expo app, plus enclosure and battery
- [x] D3 Decent-compatible BLE service goes in M4 (Beanconqueror)
- [x] D4 App targets Android only
- [x] D5 No battery switch: JST on the cell lead; never plug both USB ports at once
- [x] D1 The scale owns the brew session; phone and pet are views/remotes
- [x] D6 Pin map: D0 battery, D1 Button A (wake), D2 HX711 SCK, D3 HX711 DOUT, D4/D5 I²C, D8 Button B
- [x] D7 Accuracy: 0.1 g display, Must/Target/Stretch table in [[Milestones and TODO]]
- [x] D8 No buzzer
- [x] D9 Open source: code MIT; CAD CERN-OHL-P-2.0; docs CC BY 4.0
- [x] D10 2 kg hedge cell: not now, only if S2 fails
- [x] D11 Kanban plugin committed to git




%% kanban:settings
```
{"kanban-plugin":"board","list-collapse":[false,false,false,false,false,false,false,false,false,true,true,true,true,true,false]}
```
%%