"""scale_proto.py against the C implementation (bin/proto_dump), plus the stream analysis helpers."""
import json
import subprocess
import unittest
from pathlib import Path

import scale_proto as sp

HERE = Path(__file__).resolve().parent


class ProtoTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", str(HERE), "bin/proto_dump"], check=True, capture_output=True)
        out = subprocess.run([str(HERE / "bin/proto_dump")], check=True, capture_output=True, text=True).stdout
        cls.c = {}
        for ln in out.splitlines():
            k, v = ln.split()
            cls.c.setdefault(k, []).append(bytes.fromhex(v))

    def test_live_matches_c(self):
        l = sp.Live(200, 3, 2, 2, -123456, -321, 4000000000, 99)
        self.assertEqual(sp.encode_live(l), self.c["live"][0])
        self.assertEqual(sp.decode_live(self.c["live"][0]), l)

    def test_state_matches_c(self):
        s = sp.State(1, 1, 3, 12, 0x0D, 3333, -5)
        self.assertEqual(sp.encode_state(s), self.c["state"][0])
        d = sp.decode_state(self.c["state"][0])
        self.assertEqual(d, s)
        self.assertTrue(d.auto_start and d.uncalibrated and d.battery_low and not d.units_oz)

    def test_summary_matches_c(self):
        w = sp.Summary(3650, 28500, 1800, -7, 700, 203, 1199)
        self.assertEqual(sp.encode_summary(w), self.c["summary"][0])
        self.assertEqual(sp.decode_summary(self.c["summary"][0]), w)

    def test_decent_weight_matches_c(self):
        ws = [0, 1004, 1005, -1005, -3, 111800, 5000000, -5000000]
        for i, (cg, cb) in enumerate(zip(ws, self.c["decent"])):
            self.assertEqual(sp.decent_weight(cg, i % 2 == 0), cb, f"weight {cg}")

    def test_decent_decode_and_doc_vectors(self):
        g, stable = sp.decode_decent_weight(bytes.fromhex("03CE0794" "00005E"))
        self.assertEqual((g, stable), (194.0, True))
        g, stable = sp.decode_decent_weight(bytes.fromhex("03CA0065" "0000AC"))
        self.assertEqual((g, stable), (10.1, False))
        g, _ = sp.decode_decent_weight(bytes.fromhex("03CE2BAC" "010207" "00004A"))   # 10-byte, timestamped
        self.assertEqual(g, 1118.0)
        with self.assertRaises(ValueError): sp.decode_decent_weight(b"\x03\x0f\x00")
        self.assertEqual(sp.decent_command("tare", 0), bytes.fromhex("030F00000001" "0D"))
        self.assertEqual(sp.decent_command("start"), bytes.fromhex("030B03000000" "0B"))
        self.assertEqual(sp.decent_command("stop"), bytes.fromhex("030B00000000" "08"))
        self.assertEqual(sp.decent_command("zero"), bytes.fromhex("030B02000000" "0A"))

    def test_commands(self):
        self.assertEqual(sp.command(sp.CMD_TARE), b"\x01")
        self.assertEqual(sp.command(sp.CMD_SET_MODE, 2), b"\x05\x02")

    def test_short_frames_raise(self):
        for fn in (sp.decode_live, sp.decode_state, sp.decode_summary):
            with self.assertRaises(ValueError): fn(b"\x00" * 5)

    def test_vectors_file_matches_c(self):
        """docs/protocol-vectors.json is what the app tests use: it must be exactly what the C code produces."""
        v = json.loads((HERE.parent / "docs" / "protocol-vectors.json").read_text())
        for k in ("live", "state", "summary"):
            self.assertEqual(bytes.fromhex(v[k]["hex"]), self.c[k][0], k)
        self.assertEqual([bytes.fromhex(d["hex"]) for d in v["decent"]], self.c["decent"])
        self.assertEqual(sp.decode_live(bytes.fromhex(v["live"]["hex"])).weight_cg, v["live"]["fields"]["weightCg"])

    def test_uuids(self):
        self.assertEqual(sp.SERVICE, "c0ffee00-5ca1-4e00-a000-000000000001")
        self.assertEqual(sp.COMMAND, "c0ffee00-5ca1-4e00-a000-000000000004")


if __name__ == "__main__":
    unittest.main()
