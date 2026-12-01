---
tags: [design, plan, decisions]
---
# Decision Log

The plan is in [[Milestones and TODO]] (Roadmap v2). Tasks and **pending decisions (D1–D11)** are on [[Roadmap Board]]. When a decision is made, move its card to Done and record it here with the reason.

## Decided
| Date | Decision | Why |
|---|---|---|
| 2026-12-01 | Firmware: ESP-IDF via PlatformIO, NimBLE | Fine power control; NimBLE is lighter than Bluedroid |
| 2026-12-01 | 2 physical buttons (A = Tare/Go, B = Mode; long-presses for reset/settings) | Enough with phone as the rich UI |
| 2026-12-01 | Phone app: Expo (React Native) dev build with a BLE library such as `react-native-ble-plx` **(verify)** | One codebase for iOS and Android; BLE needs native code, so not Expo Go |
| 2026-12-01 | Charging: separate protected TP4056 Type-C board | XIAO's own charger lacks under-voltage protection |
| 2026-12-01 | Power path: TP4056 OUT± → XIAO BAT pads; no cell during development, fitted at assembly | Simple; battery holder and divider resistors already owned |
| 2026-12-01 | Rule: with the cell fitted, charge via the TP4056 USB-C; never plug both USB ports at once (refined by D5 below) | Otherwise both chargers charge the cell at once |
| 2026-12-01 | Pet firmware not built yet; scale and pet protocol designed together. Pet behaviour lives in the pet's repo | Avoid scope creep in this repo |
| 2026-12-01 | Enclosure and load cell mount 3D printed (Ender 3, PLA/PETG) after electronics are frozen | Board sizes must be final first |
| 2026-12-01 | Roadmap v2 + Kanban board replace v1 | v1 back-loaded risk and had no MVP (see review in [[Milestones and TODO]]) |
| 2026-12-01 | D2: MVP (v0.5) includes our Expo app, plus enclosure and battery | User wants the own app in the first usable version |
| 2026-12-01 | D3: Decent-compatible BLE service in M4 | Beanconqueror works early; a known-good test client |
| 2026-12-01 | D4: app targets Android only | Avoids Apple signing cost and friction; iOS moved to Later |
| 2026-12-01 | D5: no battery switch; JST on the cell lead; never plug both USB ports at once | User's choice; enclosure must keep the JST reachable, M6 bench-checks flashing with the cell connected |
| 2026-12-01 | D1: the scale owns the brew session (mode, timer, recipe step, log); phone and pet are views and remote controls | One implementation of brew logic; standalone use and the pet work without the phone |
| 2026-12-01 | D6: pin map D0 battery divider, D1 Button A (wake), D2 HX711 SCK, D3 HX711 DOUT, D4/D5 I²C, D8 Button B (see [[Hardware and Power]]) | Only D0–D2 can wake and read analog; SCK must be held high in deep sleep |
| 2026-12-01 | D7: 0.1 g display with Must/Target/Stretch metrics (see [[Milestones and TODO#Accuracy targets (D7)]]) | Target derived from the noise budget with ~1.5× margin |
| 2026-12-01 | D8: no buzzer | Not needed; feedback is visual on the OLED and in the app |
| 2026-12-01 | D9: open source. Code (firmware, app, tools) MIT; CAD CERN-OHL-P-2.0; docs and vault CC BY 4.0 | Permissive throughout; easy for others to build on. Swap to GPL/CERN-OHL-S if copyleft is wanted |
| 2026-12-01 | D10: no 2 kg hedge cell for now; order only if S2 misses the Must noise target | Avoid spending before measuring |
| 2026-12-01 | D11: commit the Obsidian Kanban plugin to git | Board renders for anyone who opens the vault |

## Items to verify
Everything marked **(verify)** across the vault. Highest value: XIAO C6 pin map and deep-sleep GPIO hold, HX711 noise figures, NimBLE multi-connection RAM, Decent protocol name/UUID rules, iOS signing path.
