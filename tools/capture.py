#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["pyserial"]
# ///
"""Record the raw HX711 stream from the scale firmware into a CSV trace.

  uv run tools/capture.py --port /dev/cu.usbmodem1101 --seconds 600 --out data/traces/rest_10min.csv

Only firmware lines starting "D," are saved; log lines are echoed with a "# " prefix on stderr.
Prints the sample rate and any gaps every 5 s, so you can see a bad wiring or a slow link immediately.
"""
import argparse
import sys
import time

import serial
from serial.tools import list_ports


def pick_port() -> str:
    ports = [p.device for p in list_ports.comports() if "usbmodem" in p.device or "ttyACM" in p.device]
    if len(ports) != 1:
        raise SystemExit(f"pass --port (found: {ports or 'none'})")
    return ports[0]


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float, default=60.0)
    ap.add_argument("--out", required=True)
    a = ap.parse_args()

    port = a.port or pick_port()
    print(f"capturing {a.seconds:.0f}s from {port} -> {a.out}", file=sys.stderr)
    n = gaps = 0
    last_seq = None
    t0 = time.monotonic()
    last_report = t0
    n_report = 0
    with serial.Serial(port, a.baud, timeout=1) as s, open(a.out, "w") as f:
        s.reset_input_buffer()
        while time.monotonic() - t0 < a.seconds:
            line = s.readline().decode("ascii", errors="replace").strip()
            if not line:
                continue
            if not line.startswith("D,"):
                print("# " + line, file=sys.stderr)
                continue
            parts = line.split(",")
            if len(parts) != 4:
                continue  # truncated line at start/stop
            try:
                seq = int(parts[1])
                int(parts[2]); int(parts[3])
            except ValueError:
                continue
            if last_seq is not None and seq != last_seq + 1:
                gaps += seq - last_seq - 1
            last_seq = seq
            f.write(line + "\n")
            n += 1
            n_report += 1
            now = time.monotonic()
            if now - last_report >= 5:
                print(f"  {n} samples, {n_report / (now - last_report):.1f} Hz, {gaps} dropped", file=sys.stderr)
                last_report, n_report = now, 0
    print(f"done: {n} samples, {gaps} dropped", file=sys.stderr)


if __name__ == "__main__":
    main()
