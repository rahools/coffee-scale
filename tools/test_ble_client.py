"""The decision logic of ble_client.py (no radio, no bleak needed)."""
import unittest

import scale_proto as sp
from ble_client import analyse_decent, analyse_live


def live(seq): return sp.Live(seq & 0xFF, 1, 1, 2, 0, 0, 0, 90)


class AnalyseTest(unittest.TestCase):
    def test_clean_10hz_stream_passes(self):
        ok, msg = analyse_live([(i * 0.1, live(i)) for i in range(30)], 8)
        self.assertTrue(ok, msg)
        self.assertIn("10.0 Hz", msg)

    def test_slow_stream_fails(self):
        ok, msg = analyse_live([(i * 1.0, live(i)) for i in range(10)], 8)
        self.assertFalse(ok)
        self.assertIn("below", msg)

    def test_dropped_frames_are_counted_and_the_sequence_wraps(self):
        frames = [(i * 0.1, live(i)) for i in range(250, 270)]            # wraps 255 -> 0, no gaps
        self.assertTrue(analyse_live(frames, 8)[0])
        del frames[5]
        ok, msg = analyse_live(frames, 8)
        self.assertFalse(ok)
        self.assertIn("1 dropped", msg)

    def test_too_few_frames(self):
        self.assertFalse(analyse_live([(0, live(0))], 8)[0])

    def test_decent_stream(self):
        frames = [(i * 0.1, sp.decent_weight(100 * i, True)) for i in range(30)]
        self.assertTrue(analyse_decent(frames, 8)[0])
        frames[3] = (0.3, frames[3][1][:6] + b"\x00")                       # corrupt one checksum
        ok, msg = analyse_decent(frames, 8)
        self.assertFalse(ok)
        self.assertIn("XOR", msg)
        self.assertFalse(analyse_decent([(i * 0.5, sp.decent_weight(0, True)) for i in range(10)], 8)[0])
        self.assertFalse(analyse_decent([], 8)[0])


if __name__ == "__main__":
    unittest.main()
