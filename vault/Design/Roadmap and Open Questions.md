---
tags: [design, plan]
---
# Roadmap and Open Questions

> The detailed plan now lives in [[Milestones and TODO]]. The phases below are the early summary.

## Phases
1. **Bench**: HX711 read, calibration, filter + stability, serial plots. Decide HX711 vs. better ADC based on noise. ([[Core Algorithms]])
2. **Standalone scale**: OLED UI, tare, timer, flow, Weigh + Pour-over + Espresso modes, buttons, sleep. ([[UI and Buttons]], [[Scale Modes]])
3. **Power**: charge path, battery gauge, deep sleep measurements. ([[Hardware and Power]])
4. **BLE custom service** + simple Web Bluetooth page; pet integration. ([[BLE Design]])
5. **Recipes**: on-device presets, phone push, guided mode. ([[Brew Methods and Recipes]])
6. **Compatibility**: Decent-protocol service for third-party apps; OTA updates.

## Decisions made
- **Enclosure and load cell mount**: designed together and 3D printed, after the electronics are finalised. See [[Enclosure and Mounting]].
- **Charging**: separate charge/protection board (XIAO has no undervolt protection). Module still to be chosen: needs over-discharge protection and a boost/LDO output into the XIAO.
- **Buttons**: 2 (A = Tare/Go, B = Mode; long-presses for reset/settings).
- **Phone client**: Expo (React Native) with a BLE library such as `react-native-ble-plx` **(verify)**. Requires a development build, not Expo Go, because BLE is native code. Ships to iOS and Android from one codebase; web needs a separate Web Bluetooth path.
- **Firmware**: ESP-IDF via PlatformIO, with NimBLE for BLE.

- **Pet firmware**: not built yet, so we define the BLE protocol for scale and pet together (see [[BLE Design]]).
- **Parts on hand**: charge/protection board and load cell already owned.

## Open questions (decide with you)
- [x] Charge board: TP4056 Type-C with protection; load cell: 5 kg bar. Details in [[Hardware and Power]].
- [x] Power path: TP4056 OUT± to XIAO BAT pads. During development no cell is fitted; the XIAO runs from USB. The cell is added at assembly. Holder and divider resistors already owned. **Rule:** once the cell and TP4056 are fitted, charge through the TP4056 USB-C port, and unplug the cell (or avoid XIAO USB) when flashing, since the XIAO's charger would otherwise also charge the cell. See [[Hardware and Power]].
- [ ] Load cell mounting and platform design.
- [ ] Buzzer yes/no?
- [ ] HX711 80 SPS: does your breakout expose the RATE pin?

## Items to verify
Everything marked **(verify)** in other notes, especially ESP32-C6 BLE multi-connection limits, XIAO charge current, and power numbers.
