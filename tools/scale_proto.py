"""Python mirror of firmware/components/scale_core/src/scale_proto.c (spec: docs/protocol.md).
No dependencies. test_proto.py checks this against the C code byte for byte."""
import struct
from dataclasses import dataclass

VERSION = 1

# custom service c0ffee00-5ca1-4e00-a000-0000000000NN
def _uuid(n):
    return f"c0ffee00-5ca1-4e00-a000-{n:012x}"

SERVICE = _uuid(1)
LIVE = _uuid(2)
STATE = _uuid(3)
COMMAND = _uuid(4)
SUMMARY = _uuid(5)
BATTERY_LEVEL = "00002a19-0000-1000-8000-00805f9b34fb"
DECENT_SERVICE = "0000fff0-0000-1000-8000-00805f9b34fb"
DECENT_NOTIFY = "0000fff4-0000-1000-8000-00805f9b34fb"
DECENT_WRITE = "000036f5-0000-1000-8000-00805f9b34fb"

MODES = ["weigh", "pour-over", "espresso"]
STATES = ["idle", "armed", "running", "stopped"]

CMD_TARE, CMD_TIMER_START, CMD_TIMER_STOP, CMD_TIMER_RESET, CMD_SET_MODE, CMD_SET_AUTO_START = 1, 2, 3, 4, 5, 6

LIVE_FMT = "<BBBBihIBB"     # seq flags mode state weight_cg flow_cg_s elapsed_ms battery reserved
STATE_FMT = "<BBBBBHi"      # version mode state battery flags battery_mv dose_cg
SUMMARY_FMT = "<iIihhhH"    # yield duration dose avg_flow peak_flow ratio n_points
assert struct.calcsize(LIVE_FMT) == 16 and struct.calcsize(STATE_FMT) == 11 and struct.calcsize(SUMMARY_FMT) == 20


@dataclass
class Live:
    seq: int; flags: int; mode: int; state: int; weight_cg: int; flow_cg_s: int; elapsed_ms: int; battery_pct: int

    @property
    def grams(self): return self.weight_cg / 100
    @property
    def stable(self): return bool(self.flags & 1)
    @property
    def uncalibrated(self): return bool(self.flags & 2)


@dataclass
class State:
    version: int; mode: int; state: int; battery_pct: int; flags: int; battery_mv: int; dose_cg: int

    @property
    def auto_start(self): return bool(self.flags & 1)
    @property
    def units_oz(self): return bool(self.flags & 2)
    @property
    def uncalibrated(self): return bool(self.flags & 4)
    @property
    def battery_low(self): return bool(self.flags & 8)


@dataclass
class Summary:
    yield_cg: int; duration_ms: int; dose_cg: int; avg_flow_cg_s: int; peak_flow_cg_s: int; ratio_x100: int; n_points: int


def encode_live(l: Live) -> bytes:
    return struct.pack(LIVE_FMT, l.seq, l.flags, l.mode, l.state, l.weight_cg, l.flow_cg_s, l.elapsed_ms, l.battery_pct, 0)


def decode_live(b: bytes) -> Live:
    if len(b) < 16: raise ValueError("live frame too short")
    seq, flags, mode, state, w, flow, el, batt, _ = struct.unpack(LIVE_FMT, b[:16])
    return Live(seq, flags, mode, state, w, flow, el, batt)


def encode_state(s: State) -> bytes:
    return struct.pack(STATE_FMT, s.version, s.mode, s.state, s.battery_pct, s.flags, s.battery_mv, s.dose_cg)


def decode_state(b: bytes) -> State:
    if len(b) < 11: raise ValueError("state frame too short")
    return State(*struct.unpack(STATE_FMT, b[:11]))


def encode_summary(s: Summary) -> bytes:
    return struct.pack(SUMMARY_FMT, s.yield_cg, s.duration_ms, s.dose_cg, s.avg_flow_cg_s, s.peak_flow_cg_s, s.ratio_x100, s.n_points)


def decode_summary(b: bytes) -> Summary:
    if len(b) < 20: raise ValueError("summary frame too short")
    return Summary(*struct.unpack(SUMMARY_FMT, b[:20]))


def command(op: int, arg=None) -> bytes:
    return bytes([op]) if arg is None else bytes([op, arg])


# ---- Decent ----
def decent_xor(b: bytes) -> int:
    x = 0
    for v in b: x ^= v
    return x


def decent_weight(weight_cg: int, stable: bool) -> bytes:
    dg = (weight_cg + 5) // 10 if weight_cg >= 0 else -((-weight_cg + 5) // 10)
    dg = max(-32768, min(32767, dg))
    body = bytes([0x03, 0xCE if stable else 0xCA]) + struct.pack(">h", dg) + b"\x00\x00"
    return body + bytes([decent_xor(body)])


def decode_decent_weight(b: bytes):
    """-> (grams, stable). Accepts the 7-byte and the 10-byte (timestamped) frames."""
    if len(b) < 7 or b[0] != 0x03 or b[1] not in (0xCE, 0xCA): raise ValueError("not a Decent weight frame")
    return struct.unpack(">h", b[2:4])[0] / 10, b[1] == 0xCE


def decent_command(kind: str, counter: int = 0) -> bytes:
    body = {"tare": bytes([0x03, 0x0F, counter, 0, 0, 1]), "start": bytes([0x03, 0x0B, 0x03, 0, 0, 0]),
            "stop": bytes([0x03, 0x0B, 0x00, 0, 0, 0]), "zero": bytes([0x03, 0x0B, 0x02, 0, 0, 0])}[kind]
    return body + bytes([decent_xor(body)])
