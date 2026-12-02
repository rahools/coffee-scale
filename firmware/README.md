# firmware

ESP-IDF on PlatformIO for the Seeed XIAO ESP32-C6.

```
pio test -e native     # host tests (scale_core)
pio run -e xiao_c6              # the scale app
pio run -e xiao_c6_stream       # M1 bench firmware: raw counts as CSV over USB (use with tools/capture.py)
pio run -e xiao_c6 -t upload && pio device monitor
```
See [../docs/conventions.md](../docs/conventions.md) for units and toolchain notes.
