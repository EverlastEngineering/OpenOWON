#!/usr/bin/env python3
"""Tests for scripts/ac-sweep.py with a fake meter and a fake tone player."""
import csv
import importlib.util
import math
import socket
import struct
import tempfile
import threading
import unittest
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("acs", HERE / "ac-sweep.py")
acs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(acs)


class FakeBench:
    """A tone player and a meter in one: the 5 V range reads response(f) of
    the tone's level, the 50 V range response50(f) of it. Commands go
    through the real allow-list."""

    def __init__(self, level=1.0, response=lambda f: 1.0, idn="OWON,XDM1241,12345678,OpenOWON-0.2.4",
                 response50=lambda f: 1.0):
        self.level, self.response, self.idn, self.response50 = level, response, idn, response50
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
        v = self.level * (self.response(self.freq) if self.rng == "5" else self.response50(self.freq))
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

    def test_the_50v_ranges_own_roll_off_does_not_move_the_verdict(self):
        # On the meter (2026-12-16) the 50 V range reads -1.8% at 4 kHz while
        # the trimmed 5 V range is flat: judged on 5 V's own readings, PASS.
        r50 = {100: 1.0, 1000: 0.9984, 4000: 0.9818}
        rows, _ = self.run_sweep(FakeBench(response50=r50.get))
        rows, ok = acs.summarize(rows, 1.0, 4000)
        self.assertTrue(ok)
        self.assertAlmostEqual(rows[2]["dev_pct"], 0.0, places=6)
        self.assertAlmostEqual(rows[2]["dev50_pct"], -1.82, places=6)

    def test_a_timeout_drops_that_reading(self):
        bench = FakeBench()
        vals = iter(["1.0", TimeoutError("no answer"), "1.2", "1.1"])

        def query(cmd):
            v = next(vals)
            if isinstance(v, Exception):
                raise v
            return v
        bench.query = query
        bench.send = lambda cmd: None
        self.assertAlmostEqual(acs.read_range(bench, "5", 4, settle=0, gap=0), 1.1)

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
        rows, _ = acs.summarize([{"freq_hz": 100.0, "v50": 1.0, "v5": 1.0},
                                 {"freq_hz": 4000.0, "v50": 0.98, "v5": 0.9}], 1.0, 4000)
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "a.csv"
            acs.write_csv(p, rows)
            before = acs.load_compare(p)
        self.assertAlmostEqual(before[4000.0], -10.0, places=6)
        self.assertIn("-10.00%", acs.table(rows, before))

    def test_compare_reads_an_older_csv_by_its_5v_column(self):
        # The first ac-sweep.py wrote dev_pct as the 5 V / 50 V ratio
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "old.csv"
            p.write_text("freq_hz,v50,v5,ratio,dev_pct,verdict\n"
                         "100.0,0.9079,0.9065,0.9985,0.0,PASS\n"
                         "4000.0,0.8913,0.7757,0.8703,-12.84,CHECK\n")
            before = acs.load_compare(p)
        self.assertAlmostEqual(before[4000.0], (0.7757 / 0.9065 - 1) * 100, places=6)

    def test_main_judges_a_saved_run_without_a_meter(self):
        with tempfile.TemporaryDirectory() as d:
            run = Path(d) / "after.csv"
            run.write_text("freq_hz,v50,v5\n100,0.9078,0.9068\n4000,0.8914,0.9092\n")
            self.assertEqual(acs.main(["--from", str(run), "--out", str(Path(d) / "o.csv")]), 0)
            run.write_text("freq_hz,v50,v5\n100,0.9079,0.9065\n4000,0.8913,0.7757\n")
            self.assertEqual(acs.main(["--from", str(run), "--out", str(Path(d) / "o.csv")]), 1)

    @unittest.skipUnless(importlib.util.find_spec("matplotlib"), "matplotlib not installed")
    def test_plot_writes_a_png_with_no_metadata(self):
        rows, _ = acs.summarize([{"freq_hz": 100.0, "v50": 1.0, "v5": 1.0},
                                 {"freq_hz": 4000.0, "v50": 0.98, "v5": 0.99}], 1.0, 4000)
        with tempfile.TemporaryDirectory() as d:
            png = Path(d) / "a.png"
            acs.plot(png, rows, "after", {100.0: 0.0, 4000.0: -14.4}, "before")
            data = png.read_bytes()
        self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
        chunks, i = set(), 8
        while i < len(data):
            n, = struct.unpack(">I", data[i:i + 4])
            chunks.add(data[i + 4:i + 8])
            i += 12 + n
        self.assertFalse(chunks & {b"tEXt", b"iTXt", b"zTXt", b"eXIf"}, chunks)

    def test_tone_file(self):
        p = acs.Afplay(level=0.5, seconds=0.1)
        path = p.wav(1000)
        with wave.open(path) as w:
            self.assertEqual((w.getnchannels(), w.getsampwidth(), w.getframerate()), (1, 2, 48000))
            self.assertEqual(w.getnframes(), 4800)


class Reconnect(unittest.TestCase):
    def test_the_meter_reconnects_after_a_timeout(self):
        """The Link's SCPI port stalled once mid-sweep (2026-12-16): the
        query times out, and the next one goes on a fresh connection."""
        srv = socket.socket()
        srv.bind(("127.0.0.1", 0))
        srv.listen(2)
        conns = []

        def serve():
            first, _ = srv.accept()                    # reads, never answers
            conns.append(first)
            first.recv(64)
            second, _ = srv.accept()
            conns.append(second)
            f = second.makefile("rwb")
            f.readline()
            f.write(b"1.2345\n")
            f.flush()
        t = threading.Thread(target=serve, daemon=True)
        t.start()
        m = acs.Meter(f"127.0.0.1:{srv.getsockname()[1]}", timeout=0.3)
        with self.assertRaises(TimeoutError):
            m.query("MEAS?")
        self.assertEqual(m.query("MEAS?"), "1.2345")
        t.join(2)
        for c in conns:
            c.close()
        srv.close()


if __name__ == "__main__":
    unittest.main()
