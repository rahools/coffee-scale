---
tags: [hardware]
---
# Hardware and Power

All specifics below are from background knowledge **(verify against datasheets)**.

## Parts actually ordered (Quartz Components order #415917, 24 Aug 2026)
| Part | Qty | Notes |
|---|---|---|
| 5 kg load cell (kitchen-scale bar, SKU MOD-QC0535) | 1 | See "5 kg load cell" below |
| HX711 amplifier module (SKU MOD-QC0876) | 2 | One spare; check RATE pin for 80 SPS |
| 0.96" OLED I²C SSD1306 (SKU MOD-QC0447) | 2 | 128×64, one spare |
| 2-pin tactile push button (SKU CNX-QC0324) | 5 | 2 needed |
| TP4056 charge + protection module, Type-C (SKU BCL-QC0875) | 1 | See "TP4056 power path" below |
Not in the order but already owned: XIAO ESP32-C6, 18650 cell (needs a holder).

### 5 kg load cell
- Resolution: 0.1 g in 5000 g is 1 part in 50,000. HX711 should manage this at 3.3 V excitation, but a 5 kg cell is stiffer and gives a smaller signal than a 1–2 kg one, so expect more noise. Plan on 0.1 g with filtering ([[Core Algorithms]]); 0.05 g is unlikely. **(verify by bench test)**
- Typical 4-wire colours: red E+, black E−, white A−, green A+ **(verify; colours vary)**. Swapped signal wires only flip the sign.
- Mount: fix one end to a base on spacers and load the free end through a platform, so the bar can flex. Bad mounting causes more error than the electronics.

### HX711 module
- Many green breakouts tie RATE to ground (10 SPS). For 80 SPS, lift or cut the RATE pin's ground link and tie RATE to VCC. **(verify on your board)**
- Run VCC at 3.3 V to match the C6 logic.

### TP4056 power path
- This is a TP4056 with protection (DW01 + FS8205-type), if it's the 6-pad kind. Check the board has the extra protection IC. **(verify)**
- Protection cuts off around 2.4–2.5 V on discharge and ~3 A overcurrent. The module's OUT± pads give raw battery voltage (about 3.0–4.2 V), not a regulated rail.
- Feeding the XIAO: either to its 5V/VBUS pin through a boost converter, or to the BAT pads. The BAT pads connect the XIAO's own charger and its regulator path. If you then plug USB into the XIAO for flashing, its charger will also charge the cell, in parallel with the TP4056. Decide the wiring before assembling. **(see open question in [[Roadmap and Open Questions]])**
- TP4056 modules can't charge and power a load cleanly at once: the load current fools the charge-termination logic. Fine for a scale as long as you accept that.
- Battery %: Seeed's guidance for the XIAO C6 is an external 1:2 divider (200 kΩ resistors) read on A0 ([Seeed wiki](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started)). Two 200–220 kΩ resistors draw ~10 µA from the cell.
- **No battery switch (decision D5)**: a JST plug on the cell lead instead. Rule: **never plug the XIAO USB and the TP4056 USB-C at the same time.** With only XIAO USB plugged in (flashing), the XIAO's charger tops up the cell at low current through the DW01 protection; M6 bench-checks that this is safe before relying on it **(verify)**. The enclosure must keep the JST reachable, and the two ports should be labelled.

## Pin budget (XIAO ESP32-C6)
Only **GPIO0–2 (D0–D2)** are low-power (LP) pins broken out. They are the only pins that can wake the chip from deep sleep, and the only ADC pins ([RIOT docs](https://doc.riot-os.org/boards/seeedstudio-xiao-esp32c6), [Seeed wiki](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started)). Three jobs need them: battery ADC, the wake button, and holding the HX711 clock high during sleep (if SCK drops low, the HX711 wakes and draws ~1.5 mA). Chosen map (decision D6; **verify GPIO numbers against Seeed's pinout**):

| Pin | GPIO | Use | Why here |
|---|---|---|---|
| D0 / A0 | GPIO0 | Battery divider | ADC; Seeed's recommended pin |
| D1 | GPIO1 | Button A (Tare/Go, wake) | LP pin, can wake from deep sleep |
| D2 | GPIO2 | HX711 SCK | LP pin, can be held high in deep sleep |
| D3 | GPIO21 | HX711 DOUT | Any digital input |
| D4 / D5 | GPIO22 / 23 | I²C SDA / SCL (OLED) | Default I²C pins |
| D8 | GPIO19 | Button B (Mode) | No wake needed |
| D6 / D7, D9, D10 | GPIO16 / 17, 20, 18 | Spare (no buzzer, D8) | D6/D7 are UART TX/RX; avoid buttons on TX |

Avoid GPIO9 (boot button, strapping).

## Standby budget (estimate, measure in spike S3)
XIAO deep sleep ~15 µA (Seeed figure) + HX711 powered down < 1 µA + OLED off ~10–20 µA + divider ~10 µA + DW01 protection ~3–6 µA ≈ **40–55 µA**. A 2500 mAh cell would last years in standby, so a power switch isn't needed for battery life (D5: no switch; JST on the cell lead).

- **Seeed XIAO ESP32-C6**: RISC-V, WiFi 6, BLE 5, 802.15.4. Has an **onboard LiPo charger on the BAT pads** — so a separate 18650 charge module may be redundant; decide between (a) 18650 → TP4056-style module with protection, outputting to the 3V7/5V path, or (b) a bare cell wired to the XIAO BAT pads. Onboard charge current is low (~100 mA), which is slow for a 2–3 Ah 18650 but fine for a scale. Use a **protected** cell/module either way.
- **HX711**: 24-bit ADC, 10/80 SPS, 2.6–5.5 V. Run at 3.3 V so its logic levels match the C6. Cheap boards have noisy references; ESPresso Scale chose ADS1232 for better quality ([ESPresso](https://github.com/jousis9/ESPresso-Scale)).
- **Load cell**: for 0.1 g resolution pick a 1–3 kg bar/single-point cell. A 1 kg cell resolves finer but limits max load (cup + kettle can exceed 1 kg → pick 2–3 kg). Mechanical stiffness, platform and overload stops matter as much as electronics.
- **OLED 128×64** I²C (SSD1306/SH1106). Shared 3.3 V. Contrast low + auto-dim to save power; OLED draws ~10–20 mA lit.
- **Buttons**: 2–3 tactile (Tare/Start, Mode, Menu). Use RTC-capable GPIOs for wake from deep sleep.
- Battery-voltage divider to an ADC pin (A0). No buzzer (decision D8).

## Power budget (estimates **verify by measuring**)
| State | Current |
|---|---|
| Active, BLE connected, OLED on | ~40–60 mA |
| Idle, OLED dimmed, BLE advertising | ~20–30 mA |
| Deep sleep | ~10–50 µA (+ regulator quiescent; HX711 power-down via SCK high >60 µs) |

A 2500 mAh 18650 ≈ 50+ h active — excellent. Dominant risk is the charger module's quiescent draw and regulator choice, not the ESP32.

## Power rules
- Auto-sleep after N min idle (configurable); wake on button or load change (needs HX711 awake — prefer button-wake).
- Put HX711 in power-down in deep sleep.
- Battery % from voltage with a discharge curve lookup; low-battery warning at ~15 %, cutoff before cell protection triggers.
- Keep analog wiring short, away from the radio antenna; add decoupling on the HX711 AVDD.
