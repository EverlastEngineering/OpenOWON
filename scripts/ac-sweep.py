#!/usr/bin/env python3
"""
AC volts frequency response: the 5 V range against the 50 V range (#11).

    scripts/ac-sweep.py <link-host | serial-port> [--freqs 100,1000,...]
                        [--out results.csv] [--compare before.csv]

Plays sine tones from this computer's audio output (macOS `afplay`, or
`--player`), and at each frequency reads the meter on the 5 V AC range and
on the 50 V AC range, 50 / 5 / 50, over SCPI with MEAS?. The 50 V range is
flat to well past 4 kHz, so the ratio 5 V / 50 V is the 5 V range's
response with the source's own flatness and level cancelled. It is shown
against the first (lowest) frequency, with PASS within --limit percent up to
--band Hz (stock: -0.85% at 4 kHz, forum #368) and CHECK otherwise.
Results go to a CSV (default results/ac-sweep-<date>-<time>.csv); --compare
adds a column from an earlier run's CSV, for a before/after.

Wiring: the headphone jack's tip (left channel) to V, its sleeve to COM.
Turn the computer's output volume up: about 1 V RMS is ideal (the 50 V
range needs well over 1% of range, 0.5 V; the 5 V range must stay below
5 V). The script checks the level at the first frequency before sweeping.

The meter: OpenOWON's application build, through the Link (its SCPI port,
5025, as host or host:port) or a serial port (/dev/..., COMn).

Safety: it only sends *IDN?, RATE F, CONF:VOLT:AC 5, CONF:VOLT:AC 50 and
MEAS?, and refuses to run unless *IDN? says OpenOWON. It sets AC volts once,
with no tone playing; after that it only switches between the 5 V and 50 V
ranges, which use the same relay setting (lib/hal/afe_table.h: neither
drives PA8 or PA13), so no relay moves with the signal on. It never writes
flash. It prints only the version from *IDN?, never the serial number.
"""
import argparse
import csv
import datetime as dt
import math
import os
import re
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import time
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

ALLOWED = re.compile(r"^(\*IDN\?|MEAS\?|RATE F|CONF:VOLT:AC (5|50))$")
CONSOLE = re.compile(r"^t=\d+s ")
DEFAULT_FREQS = [100, 200, 500, 1000, 2000, 3000, 4000, 6000, 8000, 10000, 15000]
RANGES = {"5": "CONF:VOLT:AC 5", "50": "CONF:VOLT:AC 50"}
SETTLE_S = 1.5           # after a range change: the AC filter and the app's window
READ_GAP = 0.25          # between MEAS? queries
OVERLOAD = 9e37          # SCPI's 9.9E+37
LEVEL_MIN, LEVEL_MAX = 0.5, 4.5


def is_ours(idn):
    return "OpenOWON" in idn or "XDM1241-OPEN" in idn


def version_of(idn):
    """The last *IDN? field only: never show the third (the serial number)."""
    return idn.split(",")[-1].strip()


class Meter:
    """SCPI over the Link's TCP port or a serial port; allow-listed."""

    def __init__(self, where, timeout=3.0):
        if where.startswith("/dev/") or re.match(r"^COM\d+$", where, re.I):
            import serial                                         # pyserial
            self.s = serial.Serial(where, 115200, timeout=timeout)
            time.sleep(0.2)
            self.s.reset_input_buffer()
            self._write, self._readline = self.s.write, self.s.readline
        else:
            host, _, port = where.partition(":")
            self.sock = socket.create_connection((host, int(port or 5025)), timeout=timeout)
            f = self.sock.makefile("rwb")
            self._write = lambda b: (f.write(b), f.flush())
            self._readline = f.readline

    def send(self, cmd):
        if not ALLOWED.match(cmd):
            raise ValueError(f"refusing {cmd!r}: not on the allow-list")
        self._write((cmd + "\n").encode())

    def query(self, cmd):
        self.send(cmd)
        while True:
            line = self._readline().decode(errors="replace").strip()
            if not line:
                raise TimeoutError(f"no answer to {cmd}")
            if not CONSOLE.match(line):       # the app's status line a second
                return line


class Afplay:
    """A sine tone from the audio output, until stop(). macOS afplay by
    default; --player names another command that takes a WAV path."""

    RATE = 48000

    def __init__(self, level=0.9, player="afplay", seconds=60.0):
        self.level, self.player, self.seconds = level, player, seconds
        self.dir = tempfile.mkdtemp(prefix="ac-sweep-")
        self.proc = None

    def wav(self, freq):
        path = os.path.join(self.dir, f"tone-{freq:g}.wav")
        n = int(self.RATE * self.seconds)
        amp = int(32767 * self.level)
        w = 2 * math.pi * freq / self.RATE
        frames = struct.pack(f"<{n}h", *(int(amp * math.sin(w * i)) for i in range(n)))
        with wave.open(path, "wb") as f:
            f.setnchannels(1)
            f.setsampwidth(2)
            f.setframerate(self.RATE)
            f.writeframes(frames)
        return path

    def start(self, freq):
        self.stop()
        path = self.wav(freq)
        self.proc = subprocess.Popen([self.player, path], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL)
        self._path = path
        time.sleep(0.3)

    def stop(self):
        if self.proc:
            self.proc.terminate()
            self.proc.wait()
            self.proc = None
            os.unlink(self._path)


def read_range(meter, rng, n, settle=None, gap=None, sleep=time.sleep):
    """Switch to the 5 or 50 V AC range, wait, and return the median of n
    readings (NaN if every reading was an overload or unreadable)."""
    meter.send(RANGES[rng])
    sleep(SETTLE_S if settle is None else settle)
    vals = []
    for _ in range(n):
        try:
            v = float(meter.query("MEAS?"))
            if abs(v) < OVERLOAD:
                vals.append(v)
        except ValueError:
            pass
        sleep(READ_GAP if gap is None else gap)
    return statistics.median(vals) if vals else math.nan


def measure(meter, player, freq, n, sleep=time.sleep):
    """One frequency: 50 V, 5 V, 50 V (the two 50 V readings bracket drift)."""
    player.start(freq)
    try:
        a = read_range(meter, "50", n, sleep=sleep)
        v5 = read_range(meter, "5", n, sleep=sleep)
        b = read_range(meter, "50", n, sleep=sleep)
    finally:
        player.stop()
    v50 = (a + b) / 2
    return {"freq_hz": freq, "v50": v50, "v5": v5, "ratio": v5 / v50 if v50 else math.nan}


def check_level(v50):
    """None if the tone's level suits both ranges, else what to change."""
    if math.isnan(v50) or v50 < LEVEL_MIN:
        return (f"the tone reads {v50:.3f} V on the 50 V range: turn the output volume up "
                f"(at least {LEVEL_MIN} V, about 1 V RMS is ideal), and check the wiring")
    if v50 > LEVEL_MAX:
        return f"the tone reads {v50:.3f} V: too close to the 5 V range's limit, turn it down"
    return None


def summarize(rows, limit, band):
    """Add dev_pct (the ratio against the first row's) and a verdict to each
    row; return the rows and whether every row in the band passed."""
    ref = rows[0]["ratio"]
    ok = True
    for r in rows:
        r["dev_pct"] = (r["ratio"] / ref - 1) * 100 if ref and not math.isnan(r["ratio"]) else math.nan
        if r["freq_hz"] > band:
            r["verdict"] = "-"
        elif math.isnan(r["dev_pct"]) or abs(r["dev_pct"]) > limit:
            r["verdict"] = "CHECK"
            ok = False
        else:
            r["verdict"] = "PASS"
    return rows, ok


def load_compare(path):
    with open(path, newline="") as f:
        return {float(r["freq_hz"]): float(r["dev_pct"]) for r in csv.DictReader(f)}


def table(rows, before=None):
    head = f"{'Hz':>7} {'50 V rng':>9} {'5 V rng':>9} {'5/50':>8} {'vs first':>9}"
    if before is not None:
        head += f" {'before':>8}"
    out = [head + "  verdict"]
    for r in rows:
        line = (f"{r['freq_hz']:>7g} {r['v50']:>9.4f} {r['v5']:>9.4f} {r['ratio']:>8.4f} "
                f"{r['dev_pct']:>+8.2f}%")
        if before is not None:
            b = before.get(float(r["freq_hz"]))
            line += f" {b:>+7.2f}%" if b is not None else f" {'':>8}"
        out.append(line + f"  {r['verdict']}")
    return "\n".join(out)


def write_csv(path, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    keys = ["freq_hz", "v50", "v5", "ratio", "dev_pct", "verdict"]
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=keys)
        w.writeheader()
        for r in rows:
            w.writerow({k: r[k] for k in keys})


def sweep(meter, player, freqs, n, say=print, sleep=time.sleep):
    """Check the meter, set AC volts with no tone, check the level at the
    first frequency, then measure every frequency. Returns the rows, or
    None if the meter or the level is wrong."""
    idn = meter.query("*IDN?")
    if not is_ours(idn):
        say("refusing: this meter doesn't run OpenOWON")
        return None
    say(f"meter: {version_of(idn)}")
    meter.send("RATE F")
    meter.send(RANGES["50"])                  # AC volts, set with no signal on
    sleep(SETTLE_S)
    rows = []
    for i, f in enumerate(freqs):
        if i == 0:
            player.start(f)
            try:
                lv = read_range(meter, "50", n, sleep=sleep)
            finally:
                player.stop()
            msg = check_level(lv)
            if msg:
                say(msg)
                return None
        say(f"{f:g} Hz ...")
        rows.append(measure(meter, player, f, n, sleep=sleep))
    return rows


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("meter", help="the Link's host name (e.g. openowon-xxxx.local) or a serial port")
    ap.add_argument("--freqs", default=",".join(str(f) for f in DEFAULT_FREQS),
                    help="comma-separated Hz; the first is the reference")
    ap.add_argument("--readings", type=int, default=6, help="MEAS? per range and frequency")
    ap.add_argument("--level", type=float, default=0.9, help="tone amplitude, 0-1 of full scale")
    ap.add_argument("--player", default="afplay", help="command that plays a WAV file")
    ap.add_argument("--limit", type=float, default=1.0, help="PASS within this many percent")
    ap.add_argument("--band", type=float, default=4000, help="judge up to this frequency, Hz")
    ap.add_argument("--out", default=str(ROOT / f"results/ac-sweep-{dt.datetime.now():%Y%m%d-%H%M}.csv"))
    ap.add_argument("--compare", help="an earlier run's CSV, shown alongside")
    a = ap.parse_args(argv)
    freqs = [float(x) for x in a.freqs.split(",") if x.strip()]
    if not freqs or min(freqs) <= 0 or max(freqs) > 20000:
        ap.error("frequencies must be within 0-20000 Hz")
    if not 0 < a.level <= 1:
        ap.error("--level is 0-1")
    before = load_compare(a.compare) if a.compare else None
    meter, player = Meter(a.meter), Afplay(a.level, a.player)
    rows = sweep(meter, player, freqs, a.readings)
    if rows is None:
        return 2
    rows, ok = summarize(rows, a.limit, a.band)
    print(table(rows, before))
    write_csv(a.out, rows)
    print(f"{'PASS' if ok else 'CHECK'}: within {a.limit}% up to {a.band:g} Hz. Saved {a.out}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
