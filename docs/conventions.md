# Conventions

## Units
- Weight: `int32_t` **centigrams** (1 cg = 0.01 g). Display rounds to 0.1 g.
- Time: milliseconds, `uint32_t` for timestamps (esp_timer-derived), `int32_t` for durations.
- Flow: centigrams per second as `int32_t`.
- No floating point in `scale_core` (the ESP32-C6 has no FPU). Use `int64_t` intermediates and round half away from zero.

## Layout
- `firmware/components/scale_core`: pure C, no ESP-IDF includes, host-tested (`pio test -e native`).
- Components: `scale_core` (pure C, host-tested: no ESP-IDF includes), `drivers` (HX711, SSD1306, buttons, ADC, NVS), `ble` (NimBLE). `ui` lives in `scale_core` because it only draws into a framebuffer.
- `firmware/src`: `main` only wires components together.
- `data/traces/`: recorded load-cell traces replayed by host tests.

## Code
- C11, `-Wall -Wextra -Werror` on host builds. Names: `scale_<module>_<verb>`, types end in `_t`.
- Errors: functions that can fail return `bool` (pure core) or `esp_err_t` (drivers). No `assert` for runtime conditions.
- Logging: `ESP_LOGx` with a per-file `TAG`; never log from the HX711 read path.

## Bench tools (`tools/`)
- `uv run tools/capture.py --port <port> --seconds 600 --out data/traces/<name>.csv`: record the raw stream from the M1 firmware (lines `D,<seq>,<ts_us>,<raw>`).
- `make -C tools` builds `bin/replay`, which runs a trace through the same `scale_core` chain the firmware uses.
- `tools/metrics.py <trace> --cpk <counts_per_kg> [--from s --to s] [--auto]`: noise, drift, flicker, events, graded against D7.
- `tools/synth.py <rest|pour|bump|kettle>`: synthetic traces for tests. `make -C tools test` runs the end-to-end tests.
- Trace naming: `data/traces/<what>_<duration or weight>.csv` (e.g. `rest_10min.csv`, `cal_500g.csv`). Keep traces under ~2 MB so the repo stays small.

## Toolchain
- PlatformIO needs Python 3.10-3.14. If your default `python3` is newer, install PlatformIO on 3.13:
  `uv tool install --python 3.13 platformio --with intelhex`
- Platform is pinned to `espressif32@6.12.0` (ESP-IDF). Do not float it.
