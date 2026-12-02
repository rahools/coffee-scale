---
tags: [hardware, m1, checklist]
---
# Bench Bring-up

What to do on the first day with the parts on the bench, in order. The firmware was written before the board was on hand, so expect to find bugs: note each one on the [[Roadmap Board]] and we fix them together.

Use `~/.local/bin/pio` (Python 3.13), see `docs/conventions.md`.

## 0. Before powering anything
- [ ] Check the TP4056 board has the protection chip (DW01 + 8205) and the HX711 RATE pin wiring ([[Hardware and Power]]).
- [ ] **Never plug both USB ports (XIAO and TP4056) at once.** No cell connected during bring-up.
- [ ] Verify the XIAO pin numbers against Seeed's pinout: D0..D5, D8 map to GPIO 0, 1, 2, 21, 22, 23, 19 (`firmware/components/drivers/include/board_pins.h`).

## 1. Flash and see logs (finishes S1 and M0)
`pio run -e xiao_c6_stream -t upload && pio device monitor`
- Expect: `coffee-scale M1 stream firmware, idf 5.5.0`, then either data lines or `no data from HX711`.
- If the board is not detected, hold BOOT while plugging in USB, then upload again.

## 2. HX711 wiring (S2)
Wiring: VCC 3.3 V, GND, SCK = D2, DOUT = D3. Cell: E+/E- to the module, A+/A- signal (swap A+/A- if the sign is wrong).
- Expect `D,<seq>,<ts_us>,<raw>` lines at **10 Hz** (RATE tied to GND) or **80 Hz** after the RATE mod.
- A raw value stuck at 8388607 or -8388608 means a disconnected or miswired cell.
- Record: `uv run tools/capture.py --seconds 600 --out data/traces/rest_10min.csv`, then
  `make -C tools && python3 tools/metrics.py data/traces/rest_10min.csv --cpk 430000 --from 30`
  (430000 counts/kg is only an estimate: noise in grams scales with it, so redo this after calibration).

## 3. The full scale app
`pio run -e xiao_c6 -t upload`
- OLED on D4/D5 (SDA/SCL), address 0x3C; buttons between D1 / D8 and GND.
- First boot shows `UNCALIBRATED`: hold B → settings → CALIBRATE (empty, then a known mass).
- Check: tare works, mode cycles, the timer runs, auto-start triggers on a pour and ignores a bump, the display sleeps after the auto-off time and Button A wakes it.

## 4. Bluetooth (M4)
The `xiao_c6` app advertises as "Decent Scale" (see `docs/protocol.md`). Do this after step 3 works.
- [ ] nRF Connect (phone): the scale is listed; connect; subscribe to the Live characteristic `c0ffee00-5ca1-4e00-a000-000000000002`: expect 1 frame a second at rest, 10 a second while you press on the platter.
- [ ] `uv run tools/ble_client.py watch` prints weight/flow/timer. `uv run tools/ble_client.py cmd tare` makes the OS offer to pair: accept.
- [ ] `uv run tools/ble_client.py selftest` (it starts, stops and resets the timer): every line should say PASS. Paste any FAIL into the board.
- [ ] Phone and laptop connected together, both ≥ 10 Hz while the timer runs. Then check raw HX711 noise did not get worse (run the step 2 rest capture with a client connected).
- [ ] Beanconqueror: add a Decent scale, connect, tare from the app, log a brew. If it does not find the scale, the name is the first suspect.
- [ ] Remove the bond in the phone's Bluetooth settings and pair again: it should recover (the scale replaces a repeated bond).

## 5. The Android app (M5)
See `app/README.md`. With the phone on USB debugging: `cd app && npm install && npx expo run:android` (about 5 GB free disk).
- [ ] The app opens on the demo scale: Start runs a simulated pour, Stop saves a brew into History, the brew opens with its curve, CSV export opens the share sheet.
- [ ] Settings → turn the demo off → Scan: the board is listed → tap it. Weight, flow and timer follow the board. Tare, Start, Stop, Reset and the mode switch act on it (the first one asks to pair).
- [ ] Walk out of range and back: the banner says reconnecting, then it recovers by itself.
- [ ] A real brew with the board is saved with the same numbers the OLED showed.

## 6. Capture the trace library (M1 exit)
Rest 10 min, 100 g and 500 g placed, slow pour, fast pour, bump, kettle placed, cup removed. Then re-tune the chain on them ([[Signal Chain Results]]).

## Known gaps and guesses to check
- BLE: no pairing window yet (any nearby phone can bond and send tare/timer commands), connection parameters are left to the phone, and the brew curve download is not built. The NimBLE host runs next to the HX711 ISR on a single core: S4 checks that reads stay clean.
- The OLED is assumed to be an SSD1306 (the common 0.96" module). A 1.3" SH1106 needs a column offset.
- ADC calibration on GPIO0 and the 1:2 divider are untested; compare `board_battery_mv()` with a multimeter.
- Deep-sleep wake on Button A (GPIO1) and the HX711 SCK latch on GPIO2 use the LP-IO API: measure standby current (S3).
- Default counts/kg (430000) is an estimate for a 1 mV/V cell at 3.3 V.
