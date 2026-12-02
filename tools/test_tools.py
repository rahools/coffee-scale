"""End-to-end test of the host tools on synthetic traces: synth.py -> bin/replay -> metrics.py."""
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
CPK = "430000"


def run(*args):
    return subprocess.run([sys.executable, *map(str, args)], capture_output=True, text=True, check=True).stdout


class ToolsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        subprocess.run(["make", "-C", str(HERE), "bin/replay"], check=True, capture_output=True)
        cls.tmp = tempfile.TemporaryDirectory()

    @classmethod
    def tearDownClass(cls):
        cls.tmp.cleanup()

    def trace(self, scenario, seconds=60, seed=1):
        p = Path(self.tmp.name) / f"{scenario}_{seed}.csv"
        run(HERE / "synth.py", scenario, "--seconds", seconds, "--seed", seed, "--out", p)
        return p

    def metrics(self, p, *extra):
        return json.loads(run(HERE / "metrics.py", p, "--cpk", CPK, "--json", *extra))

    def test_rest_noise_meets_target(self):
        m = self.metrics(self.trace("rest", 120), "--from", "5")
        self.assertAlmostEqual(m["rate_hz"], 80, delta=1)
        self.assertEqual(m["dropped"], 0)
        self.assertAlmostEqual(m["raw_noise_g_rms"], 0.14, delta=0.02)
        self.assertLess(m["smoothed_noise_g_rms"], 0.05)
        self.assertIn(m["noise_level"], ("Target", "Stretch"))
        self.assertEqual(m["events"], [])

    def test_pour_start_stop(self):
        m = self.metrics(self.trace("pour"), "--auto")
        kinds = [e["event"] for e in m["events"]]
        self.assertEqual(kinds, ["start", "stop"])
        self.assertTrue(5.0 < m["events"][0]["t_s"] < 7.0)
        self.assertTrue(38.0 < m["events"][1]["t_s"] < 42.0)

    def test_bump_and_kettle_do_not_start(self):
        for sc in ("bump", "kettle"):
            m = self.metrics(self.trace(sc, 40), "--auto")
            self.assertEqual(m["events"], [], sc)

    def test_replay_rejects_missing_cpk(self):
        r = subprocess.run([str(HERE / "bin" / "replay"), str(self.trace("rest", 5))], capture_output=True, text=True)
        self.assertNotEqual(r.returncode, 0)


if __name__ == "__main__":
    unittest.main()
