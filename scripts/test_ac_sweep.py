#!/usr/bin/env python3
"""Tests for scripts/ac-sweep.py with a fake meter and a fake tone player."""
import csv
import importlib.util
import math
import tempfile
import unittest
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("acs", HERE / "ac-sweep.py")
acs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(acs)


class FakeBench:
    """A tone player and a meter in one: the 5 V range reads response(f) of
    the tone's level, the 50 V range the level itself. Commands go through
    the real allow-list."""

    def __init__(self, level=1.0, response=lambda f: 1.0, idn="OWON,XDM1241,12345678,OpenOWON-0.2.4"):
        self.level, self.response, self.idn = level, response, idn
        self.freq, self.rng, self.sent, self.events = None, None, [], []

    # player
    def start(self, f):
        self.freq = f
        self.events.append(("tone", f))

    def stop(self):
        self.freq = None
        self.events.append(("silent",))

    # meter
    def send(self, cmd):
        if not acs.ALLOWED.match(cmd):
            raise ValueError(f"refusing {cmd!r}")
        self.sent.append(cmd)
        if cmd.startswith("CONF:VOLT:AC"):
            self.rng = cmd.split()[-1]
            self.events.append(("range", self.rng, self.freq))

    def query(self, cmd):
        self.send(cmd)
        if cmd == "*IDN?":
            return self.idn
        if self.freq is None:
            return "0.0001"
        v = self.level * (self.response(self.freq) if self.rng == "5" else 1.0)
        return "9.9E+37" if self.rng == "5" and v > 5.5 else f"{v:.5f}"


def nosleep(_):
    pass


class Sweep(unittest.TestCase):
    def run_sweep(self, bench, freqs=(100, 1000, 4000), n=3):
        said = []
        rows = acs.sweep(bench, bench, list(freqs), n, say=said.append, sleep=nosleep)
        return rows, said

    def test_flat_meter_passes(self):
        bench = FakeBench()
        rows, said = self.run_sweep(bench)
        rows, ok = acs.summarize(rows, 1.0, 4000)
        self.assertTrue(ok)
        self.assertEqual([r["verdict"] for r in rows], ["PASS"] * 3)
        self.assertAlmostEqual(rows[2]["dev_pct"], 0.0, places=6)

    def test_roll_off_is_reported_against_the_first_frequency(self):
        # Issue #11's 0.2.3 numbers: -5.8% at 2 kHz, -9.7% at 4 kHz
        resp = {100: 1.0, 2000: 0.942, 4000: 0.903, 8000: 0.7}
        rows, _ = self.run_sweep(FakeBench(response=resp.get), freqs=(100, 2000, 4000, 8000))
        rows, ok = acs.summarize(rows, 1.0, 4000)
        self.assertFalse(ok)
        self.assertAlmostEqual(rows[2]["dev_pct"], -9.7, places=6)
        self.assertEqual([r["verdict"] for r in rows], ["PASS", "CHECK", "CHECK", "-"])

    def test_source_level_cancels(self):
        rows, _ = self.run_sweep(FakeBench(level=1.37, response=lambda f: 0.99 if f > 500 else 1.0))
        rows, _ = acs.summarize(rows, 1.0, 4000)
        self.assertAlmostEqual(rows[1]["dev_pct"], -1.0, places=6)

    def test_refuses_a_meter_not_running_openowon(self):
        bench = FakeBench(idn="OWON,XDM1241,12345678,V4.9.1,3")
        rows, said = self.run_sweep(bench)
        self.assertIsNone(rows)
        self.assertEqual(bench.sent, ["*IDN?"])
        self.assertIn("refusing", said[0])

    def test_never_prints_the_serial_number(self):
        _, said = self.run_sweep(FakeBench())
        self.assertNotIn("12345678", "\n".join(said))
        self.assertIn("OpenOWON-0.2.4", said[0])

    def test_ac_volts_is_set_before_any_tone(self):
        bench = FakeBench()
        self.run_sweep(bench)
        first_tone = next(i for i, e in enumerate(bench.events) if e[0] == "tone")
        first_range = next(i for i, e in enumerate(bench.events) if e[0] == "range")
        self.assertLess(first_range, first_tone)
        self.assertIsNone(bench.events[first_range][2])

    def test_only_allowed_commands(self):
        bench = FakeBench()
        self.run_sweep(bench)
        self.assertEqual(set(bench.sent), {"*IDN?", "RATE F", "CONF:VOLT:AC 50", "CONF:VOLT:AC 5", "MEAS?"})
        for bad in ("CONF:VOLT:DC 5", "DOWNLOAD", "CONF:VOLT:AC 500", "DIAG:ROW 1 1"):
            with self.assertRaises(ValueError):
                bench.send(bad)

    def test_level_too_low_or_high_stops_before_the_sweep(self):
        for level in (0.2, 4.8):
            rows, said = self.run_sweep(FakeBench(level=level))
            self.assertIsNone(rows)
            self.assertIn("50 V range" if level < 1 else "too close", said[-1])

    def test_overloads_are_dropped_not_averaged(self):
        bench = FakeBench()
        vals = iter(["1.0", "9.9E+37", "1.2", "1.1"])
        bench.query = lambda cmd: next(vals)
        bench.send = lambda cmd: None
        self.assertAlmostEqual(acs.read_range(bench, "5", 4, settle=0, gap=0), 1.1)
        bench.query = lambda cmd: "9.9E+37"
        self.assertTrue(math.isnan(acs.read_range(bench, "5", 3, settle=0, gap=0)))


class Files(unittest.TestCase):
    def test_csv_round_trip_and_compare(self):
        rows, _ = acs.summarize([{"freq_hz": 100.0, "v50": 1.0, "v5": 1.0, "ratio": 1.0},
                                 {"freq_hz": 4000.0, "v50": 1.0, "v5": 0.9, "ratio": 0.9}], 1.0, 4000)
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "a.csv"
            acs.write_csv(p, rows)
            before = acs.load_compare(p)
        self.assertAlmostEqual(before[4000.0], -10.0, places=6)
        self.assertIn("-10.00%", acs.table(rows, before))

    def test_tone_file(self):
        p = acs.Afplay(level=0.5, seconds=0.1)
        path = p.wav(1000)
        with wave.open(path) as w:
            self.assertEqual((w.getnchannels(), w.getsampwidth(), w.getframerate()), (1, 2, 48000))
            self.assertEqual(w.getnframes(), 4800)


if __name__ == "__main__":
    unittest.main()
