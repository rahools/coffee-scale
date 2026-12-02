---
tags: [research, ble]
---
# BLE Design

## Key facts
- **ESP32-C6 supports BLE 5 only — no Bluetooth Classic.** "Bluetooth" here must mean BLE. Classic-serial projects like [coffee-drip-scale](https://github.com/nathandao/coffee-drip-scale) don't carry over. **(verify on datasheet)**
- Scale = **peripheral/GATT server**; phone and desktop pet are **centrals**. NimBLE on ESP-IDF/Arduino-ESP32 can handle several simultaneous connections (default max is configurable; 2–3 is fine). **(verify config)**
- iOS Safari has no Web Bluetooth; Android Chrome and desktop Chrome do. For iOS use a native app or Bluefy-style browser. Apps like Beanconqueror are native.

## Option A: custom GATT (full control)
Service `coffee-scale` (128-bit UUID):
| Characteristic | Props | Content |
|---|---|---|
| Weight | notify | int32 centigrams or float + flags (stable), ~10–20 Hz |
| Timer/Flow | notify | elapsed ms, flow g/s ×100 |
| State | read/notify | mode, running, battery %, charging, recipe step |
| Command | write | tare, start/stop/reset timer, set mode, select recipe, calibrate |
| Recipe | write/read | chunked JSON/CBOR |
| Brew summary | notify/indicate | end-of-brew stats |
Standard **Battery Service (0x180F)** for battery level. Use a compact binary frame for the live stream (MTU 247 is plenty).

## Option B: emulate an existing scale protocol
Reuse existing apps (Beanconqueror, Decent apps, etc.) by speaking a known protocol.
- **Decent Scale** protocol is published by Decent ([Decent Scale API](https://decentespresso.com/decentscale_api), [programmer's guide](https://decentespresso.com/docs/programmers_guide_to_the_half_decent_scale)), and a clone exists: [almost-decent-scale](https://github.com/tadelv/almost-decent-scale) (ESP32 + HX711).
- **Verified:** Beanconqueror (iOS/Android) supports the Decent Scale and lists DIY Decent-API scales, including almost-decent-scale, as compatible ([Beanconqueror devices](https://beanconqueror.gitbook.io/beanconqueror/devices/compatible-devices)). This is the cheapest route to a working phone app, which is why it moved into M4 in [[Milestones and TODO]].
- Still to check: whether apps find the scale by device-name prefix, and the exact UUIDs and checksums **(verify against the API doc)**.
- Acaia and Bookoo protocols: searched but nothing authoritative found; reverse-engineered notes exist in various apps' sources **(research later)**.

## Implemented (M4, written ahead of hardware)
The byte-level spec is `docs/protocol.md`. Decent details are now **verified against the published API** (service `0xFFF0`, notify `0xFFF4`, write `0x36F5`, 7-byte frames with an XOR, weight in 0.1 g big-endian) and cross-checked with the Half Decent Scale firmware. Beanconqueror lists DIY Decent-API scales as supported ([compatible devices](https://beanconqueror.com/blog/compatible-devices/)); whether it matches on the exact name `Decent Scale` is still open (S7). Not done: the chunked brew-curve download (v1.1) and a pairing window.

## Recommendation
Do **both**: expose the custom service for your pet/phone features, and (phase 2) add a Decent-compatible service so third-party apps work. Check that two services' advertising fits in the 31-byte packet (put the name in the scan response).

## Phone vs. desktop pet
- Pet subscribes to State + Timer/Flow only; reacts (e.g. celebrates on hitting target, "pour slower" face when flow too high).
- Phone additionally writes Commands and Recipes.
- Use **LE Secure Connections with bonding** for the phone; the pet can bond too. Avoid unauthenticated Command writes.
- Reconnect fast and save power: advertise slowly (1 s) when idle; shut BLE off in deep sleep, wake on button.

## Power cost
Notify at 10–20 Hz with connection interval ≈ 30–50 ms keeps the radio duty low (tens of mA average peaks, ~10 mA average) **(verify by measurement)**. Drop to 1 Hz or stop notifications when idle.
