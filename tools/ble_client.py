#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.10"
# dependencies = ["bleak>=0.22"]
# ///
"""Talk to the scale over BLE. Protocol: docs/protocol.md.

  ble_client.py scan                      list scales in range
  ble_client.py watch [--seconds 10]      print live weight / flow / timer
  ble_client.py cmd tare|start|stop|reset|mode N|auto 0|1
  ble_client.py selftest                  protocol checks against a real board (starts and resets the timer)

--address picks a device (default: the first one advertising the scale's service).
The first command write makes the OS ask to pair: accept it. Writes need an encrypted link by design."""
import argparse
import asyncio
import sys
import time

import scale_proto as sp


# ---------- pure analysis (unit-tested in test_ble_client.py, no radio needed) ----------
def analyse_live(frames, min_hz):
    """frames: [(t_seconds, Live)]. Returns (ok, message): rate, dropped notifications, monotonic timer."""
    if len(frames) < 3: return False, f"only {len(frames)} live frames"
    span = frames[-1][0] - frames[0][0]
    hz = (len(frames) - 1) / span if span > 0 else 0.0
    gaps = sum(((b[1].seq - a[1].seq) & 0xFF) - 1 for a, b in zip(frames, frames[1:]))
    if hz < min_hz: return False, f"{hz:.1f} Hz is below {min_hz} Hz"
    if gaps: return False, f"{gaps} dropped notification(s) (seq gaps)"
    return True, f"{hz:.1f} Hz, no dropped frames"


def analyse_decent(frames, min_hz):
    """frames: [(t_seconds, bytes)] from FFF4: 7-byte weight frames with a valid XOR, at ~10 Hz."""
    w = [(t, b) for t, b in frames if len(b) >= 7 and b[1] in (0xCE, 0xCA)]
    if len(w) < 3: return False, f"only {len(w)} weight frames"
    bad = [b for _, b in w if sp.decent_xor(b[:6]) != b[6]] if len(w[0][1]) == 7 else []
    if bad: return False, f"{len(bad)} frame(s) with a wrong XOR"
    span = w[-1][0] - w[0][0]
    hz = (len(w) - 1) / span if span > 0 else 0.0
    return (hz >= min_hz), f"{hz:.1f} Hz" + ("" if hz >= min_hz else f" is below {min_hz} Hz")


# ---------- BLE ----------
async def find(address, timeout=8.0):
    from bleak import BleakScanner
    if address: return address
    found = await BleakScanner.find_device_by_filter(
        lambda d, adv: sp.SERVICE in [u.lower() for u in adv.service_uuids], timeout=timeout)
    if not found: sys.exit("no scale found (is it awake? press button A)")
    return found.address


async def cmd_scan(a):
    from bleak import BleakScanner
    for d, adv in (await BleakScanner.discover(timeout=a.seconds, return_adv=True)).values():
        if sp.SERVICE in [u.lower() for u in adv.service_uuids]:
            print(f"{d.address}  {adv.local_name or d.name}  rssi {adv.rssi}")


def fmt(l: sp.Live):
    return (f"{l.grams:9.2f} g  flow {l.flow_cg_s / 100:6.2f} g/s  t {l.elapsed_ms / 1000:6.1f} s  "
            f"{sp.MODES[l.mode]}/{sp.STATES[l.state]}{'' if l.stable else '  moving'}  batt {l.battery_pct}%")


async def cmd_watch(a):
    from bleak import BleakClient
    addr = await find(a.address)
    async with BleakClient(addr) as c:
        st = sp.decode_state(await c.read_gatt_char(sp.STATE))
        print(f"connected {addr}: protocol v{st.version}, battery {st.battery_pct}% ({st.battery_mv} mV)"
              f"{', UNCALIBRATED' if st.uncalibrated else ''}")
        await c.start_notify(sp.LIVE, lambda _, d: print(fmt(sp.decode_live(bytes(d)))))
        await c.start_notify(sp.SUMMARY, lambda _, d: print("brew summary:", sp.decode_summary(bytes(d))))
        await asyncio.sleep(a.seconds)


async def cmd_cmd(a):
    from bleak import BleakClient
    ops = {"tare": (sp.CMD_TARE, None), "start": (sp.CMD_TIMER_START, None), "stop": (sp.CMD_TIMER_STOP, None),
           "reset": (sp.CMD_TIMER_RESET, None), "mode": (sp.CMD_SET_MODE, a.arg), "auto": (sp.CMD_SET_AUTO_START, a.arg)}
    op, arg = ops[a.name]
    if op in (sp.CMD_SET_MODE, sp.CMD_SET_AUTO_START) and arg is None: sys.exit(f"'{a.name}' needs a number")
    async with BleakClient(await find(a.address)) as c:
        await c.write_gatt_char(sp.COMMAND, sp.command(op, arg), response=True)
        print("ok")


class Check:
    def __init__(self): self.failed = 0
    def __call__(self, ok, what, detail=""):
        print(f"  {'PASS' if ok else 'FAIL'}  {what}{': ' + detail if detail else ''}")
        self.failed += (not ok)


async def collect(c, uuid, seconds):
    out = []
    t0 = time.monotonic()
    await c.start_notify(uuid, lambda _, d: out.append((time.monotonic() - t0, bytes(d))))
    await asyncio.sleep(seconds)
    await c.stop_notify(uuid)
    return out


async def cmd_selftest(a):
    from bleak import BleakClient
    from bleak.exc import BleakError
    ck = Check()
    addr = await find(a.address)
    print(f"selftest against {addr}")
    async with BleakClient(addr) as c:
        svcs = {s.uuid.lower() for s in c.services}
        ck(sp.SERVICE in svcs, "custom service present")
        ck("0000180f-0000-1000-8000-00805f9b34fb" in svcs, "battery service present")
        decent = sp.DECENT_SERVICE in svcs
        print(f"  info  Decent service {'present' if decent else 'absent (build without BLE_DECENT_COMPAT)'}")

        st = sp.decode_state(await c.read_gatt_char(sp.STATE))
        ck(st.version == sp.VERSION, "protocol version", f"device v{st.version}, client v{sp.VERSION}")
        ck(0 <= st.battery_pct <= 100 and 2500 < st.battery_mv < 4500, "battery in range", f"{st.battery_pct}% {st.battery_mv} mV")
        b = (await c.read_gatt_char(sp.BATTERY_LEVEL))[0]
        ck(b == st.battery_pct, "battery service agrees with state", f"{b}% vs {st.battery_pct}%")

        await c.write_gatt_char(sp.COMMAND, sp.command(sp.CMD_TIMER_RESET), response=True)   # first write: pairing happens here
        ck(True, "command write accepted (link is encrypted)")
        try:
            await c.write_gatt_char(sp.COMMAND, bytes([0x7F]), response=True)
            ck(False, "unknown command is rejected")
        except BleakError as e:
            ck(True, "unknown command is rejected", str(e)[:60])
        try:
            await c.write_gatt_char(sp.COMMAND, sp.command(sp.CMD_SET_MODE, 9), response=True)
            ck(False, "bad argument is rejected")
        except BleakError as e:
            ck(True, "bad argument is rejected", str(e)[:60])

        await c.write_gatt_char(sp.COMMAND, sp.command(sp.CMD_TIMER_START), response=True)
        frames = [(t, sp.decode_live(d)) for t, d in await collect(c, sp.LIVE, a.seconds)]
        ok, msg = analyse_live(frames, a.min_hz)
        ck(ok, f"live stream while the timer runs", msg)
        ck(bool(frames) and frames[-1][1].state == 2, "timer reports RUNNING")
        ck(bool(frames) and frames[-1][1].elapsed_ms > (a.seconds - 1.5) * 1000, "timer advances",
           f"{frames[-1][1].elapsed_ms / 1000:.1f} s" if frames else "")

        sums = []
        await c.start_notify(sp.SUMMARY, lambda _, d: sums.append(sp.decode_summary(bytes(d))))
        await c.write_gatt_char(sp.COMMAND, sp.command(sp.CMD_TIMER_STOP), response=True)
        await asyncio.sleep(1.0)
        ck(len(sums) == 1, "summary notified when the brew stops", f"{len(sums)} received")
        if sums: ck(sums[0].duration_ms > (a.seconds - 1.5) * 1000, "summary duration", f"{sums[0].duration_ms / 1000:.1f} s")
        await c.write_gatt_char(sp.COMMAND, sp.command(sp.CMD_TIMER_RESET), response=True)

        if decent:
            dec = await collect(c, sp.DECENT_NOTIFY, 3.0)
            ok, msg = analyse_decent(dec, 8)
            ck(ok, "Decent weight stream", msg)
            acks = []
            await c.start_notify(sp.DECENT_NOTIFY, lambda _, d: acks.append(bytes(d)))
            await c.write_gatt_char(sp.DECENT_WRITE, sp.decent_command("tare", 7), response=False)
            await asyncio.sleep(1.0)
            ck(any(len(x) == 7 and x[1] == 0x0F and x[2] == 7 and x[5] == 0xFE for x in acks), "Decent tare is acknowledged")
            await c.stop_notify(sp.DECENT_NOTIFY)

    print("  ...reconnecting")
    t0 = time.monotonic()
    async with BleakClient(addr) as c:
        ck(time.monotonic() - t0 < 10, "reconnect", f"{time.monotonic() - t0:.1f} s")
        frames = [(t, sp.decode_live(d)) for t, d in await collect(c, sp.LIVE, 3.0)]
        ck(len(frames) >= 2, "live data resumes after reconnect", f"{len(frames)} frames in 3 s (idle rate is 1 Hz)")
    print("RESULT:", "all passed" if not ck.failed else f"{ck.failed} failed")
    return 1 if ck.failed else 0


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--address")
    sub = p.add_subparsers(dest="what", required=True)
    s = sub.add_parser("scan"); s.add_argument("--seconds", type=float, default=5)
    s = sub.add_parser("watch"); s.add_argument("--seconds", type=float, default=10)
    s = sub.add_parser("cmd"); s.add_argument("name", choices=["tare", "start", "stop", "reset", "mode", "auto"]); s.add_argument("arg", nargs="?", type=int)
    s = sub.add_parser("selftest"); s.add_argument("--seconds", type=float, default=5); s.add_argument("--min-hz", type=float, default=8)
    a = p.parse_args(argv)
    return asyncio.run({"scan": cmd_scan, "watch": cmd_watch, "cmd": cmd_cmd, "selftest": cmd_selftest}[a.what](a)) or 0


if __name__ == "__main__":
    sys.exit(main())
