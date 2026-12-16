#!/usr/bin/env python3
"""
AC volts frequency response of the 5 V range (#11).

    scripts/ac-sweep.py <link-host | serial-port> [--freqs 100,1000,...]
                        [--out results.csv] [--compare before.csv]
                        [--plot graph.png] [--label L] [--compare-label L]
    scripts/ac-sweep.py --from run.csv [--compare before.csv] [--plot ...]

Plays sine tones from this computer's audio output (macOS `afplay`, or
`--player`), and at each frequency reads the meter on the 5 V AC range and
on the 50 V AC range, 50 / 5 / 50, over SCPI with MEAS?. The 5 V range's
reading is shown against its own reading at the first (lowest) frequency,
with PASS within --limit percent up to --band Hz (stock: -0.85% at 4 kHz,
forum #368) and CHECK otherwise. That takes the source as flat: a
computer's audio output is, to well under 0.1 dB through 10 kHz. The 50 V
range is a column for reference, not the yardstick: it rolls off on its
own (-1.0% at 3 kHz, -1.8% at 4 kHz, -12.6% at 10 kHz on the owner's
meter, the same from a function generator on 2026-11-13,
results/acv-freq-20261113.md).

Results go to a CSV (default results/ac-sweep-<date>-<time>.csv); --compare
adds a column from an earlier run's CSV, for a before/after; --from judges
a saved run again without a meter. --plot draws the run (and --compare's)
as a PNG with no metadata, ready to attach to a post (needs matplotlib).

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
import contextlib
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
# Stock V4.9.1, 5 V range, read directly from a generator (Aldo22, forum #368)
STOCK_5V = [(100, 1.0027), (200, 1.0025), (500, 1.0021), (1000, 1.0015),
            (2000, 1.0019), (3000, 1.0009), (4000, 0.9942)]


def is_ours(idn):
    return "OpenOWON" in idn or "XDM1241-OPEN" in idn


def version_of(idn):
    """The last *IDN? field only: never show the third (the serial number)."""
    return idn.split(",")[-1].strip()


class Meter:
    """SCPI over the Link's TCP port or a serial port; allow-listed."""

    def __init__(self, where, timeout=3.0):
        self.where, self.timeout, self.sock = where, timeout, None
        if where.startswith("/dev/") or re.match(r"^COM\d+$", where, re.I):
            import serial                                         # pyserial
            self.s = serial.Serial(where, 115200, timeout=timeout)
            time.sleep(0.2)
            self.s.reset_input_buffer()
            self._write, self._readline = self.s.write, self.s.readline
        else:
            self._connect()

    def _connect(self):
        """A fresh TCP connection: after a timeout the old one is unusable."""
        if self.sock:
            with contextlib.suppress(OSError):
                self.sock.close()
        host, _, port = self.where.partition(":")
        self.sock = socket.create_connection((host, int(port or 5025)), timeout=self.timeout)
        f = self.sock.makefile("rwb")
        self._write = lambda b: (f.write(b), f.flush())
        self._readline = f.readline

    def send(self, cmd):
        if not ALLOWED.match(cmd):
            raise ValueError(f"refusing {cmd!r}: not on the allow-list")
        self._write((cmd + "\n").encode())

    def query(self, cmd):
        """The answer, or TimeoutError (the Link's port stalled once in a
        sweep, 2026-12-16: the next query goes on a new connection)."""
        self.send(cmd)
        while True:
            try:
                line = self._readline().decode(errors="replace").strip()
            except (socket.timeout, TimeoutError):
                line = ""
            if not line:
                if self.sock:
                    self._connect()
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
    readings (NaN if every reading was an overload, unreadable or lost)."""
    meter.send(RANGES[rng])
    sleep(SETTLE_S if settle is None else settle)
    vals = []
    for _ in range(n):
        try:
            v = float(meter.query("MEAS?"))
            if abs(v) < OVERLOAD:
                vals.append(v)
        except (ValueError, TimeoutError):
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
    return {"freq_hz": freq, "v50": (a + b) / 2, "v5": v5}


def check_level(v50):
    """None if the tone's level suits both ranges, else what to change."""
    if math.isnan(v50) or v50 < LEVEL_MIN:
        return (f"the tone reads {v50:.3f} V on the 50 V range: turn the output volume up "
                f"(at least {LEVEL_MIN} V, about 1 V RMS is ideal), and check the wiring")
    if v50 > LEVEL_MAX:
        return f"the tone reads {v50:.3f} V: too close to the 5 V range's limit, turn it down"
    return None


def _dev(v, ref):
    return (v / ref - 1) * 100 if ref and not math.isnan(ref) and not math.isnan(v) else math.nan


def summarize(rows, limit, band):
    """Add dev_pct (the 5 V range against its first reading), dev50_pct
    (the same for the 50 V range, for reference) and a verdict to each row;
    return the rows and whether every row in the band passed."""
    ok = True
    for r in rows:
        r["dev_pct"] = _dev(r["v5"], rows[0]["v5"])
        r["dev50_pct"] = _dev(r["v50"], rows[0]["v50"])
        if r["freq_hz"] > band:
            r["verdict"] = "-"
        elif math.isnan(r["dev_pct"]) or abs(r["dev_pct"]) > limit:
            r["verdict"] = "CHECK"
            ok = False
        else:
            r["verdict"] = "PASS"
    return rows, ok


def load_rows(path):
    with open(path, newline="") as f:
        return [{"freq_hz": float(r["freq_hz"]), "v50": float(r["v50"]), "v5": float(r["v5"])}
                for r in csv.DictReader(f)]


def load_compare(path):
    """An earlier run's 5 V deviations, worked out again from its readings
    (the first version of this script wrote dev_pct as a 5 V / 50 V ratio)."""
    rows = load_rows(path)
    return {r["freq_hz"]: _dev(r["v5"], rows[0]["v5"]) for r in rows}


def table(rows, before=None):
    head = f"{'Hz':>7} {'50 V rng':>9} {'5 V rng':>9} {'50 V':>8} {'5 V':>9}"
    if before is not None:
        head += f" {'before':>8}"
    out = [head + "  verdict"]
    for r in rows:
        line = (f"{r['freq_hz']:>7g} {r['v50']:>9.4f} {r['v5']:>9.4f} {r['dev50_pct']:>+7.2f}% "
                f"{r['dev_pct']:>+8.2f}%")
        if before is not None:
            b = before.get(float(r["freq_hz"]))
            line += f" {b:>+7.2f}%" if b is not None else f" {'':>8}"
        out.append(line + f"  {r['verdict']}")
    return "\n".join(out)


def write_csv(path, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    keys = ["freq_hz", "v50", "v5", "dev50_pct", "dev_pct", "verdict"]
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=keys)
        w.writeheader()
        for r in rows:
            w.writerow({k: r[k] for k in keys})


def plot(path, rows, label, before=None, before_label="before", band=4000, limit=1.0):
    """The 5 V range against frequency as a PNG: this run, --compare's run,
    stock from forum #368 and this run's 50 V range. No metadata."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import FixedLocator, FuncFormatter

    blue, orange = "#257de0", "#f47230"          # categorical slots 1, 2
    ink, ink2, grid = "#191919", "#666666", "#e6e6e6"
    fmax = 10000
    fig, ax = plt.subplots(figsize=(8, 4.8), dpi=150)
    for sp in ax.spines.values():
        sp.set_visible(False)
    ax.axhspan(-limit, limit, color="#f2f2f2", zorder=0)
    ax.axhline(0, color=ink2, lw=0.8, zorder=1)
    ax.axvline(band, color=ink2, lw=0.8, ls=":", zorder=1)
    ax.text(band * 1.05, 2.0, f"pass: within {limit:g}%\nup to {band / 1000:g} kHz",
            color=ink2, fontsize=8, va="center")
    ax.text(105, limit + 0.25, f"±{limit:g}%", color=ink2, fontsize=8)

    def pick(pairs):
        pairs = [p for p in pairs if p[0] <= fmax and not math.isnan(p[1])]
        return [p[0] for p in pairs], [p[1] for p in pairs]

    f, d = pick([(f, (v / STOCK_5V[0][1] - 1) * 100) for f, v in STOCK_5V])
    ax.plot(f, d, color=ink2, lw=1.5, ls="--", zorder=2,
            label="5 V range, stock V4.9.1 (Aldo22's meter, forum #368)")
    f, d = pick([(r["freq_hz"], r["dev50_pct"]) for r in rows])
    ax.plot(f, d, color="#9c9c9c", lw=1, ls=":", zorder=2, label="50 V range, same tones")
    series = []
    if before:
        series.append((sorted(before.items()), f"5 V range, {before_label}", blue, "o"))
    series.append(([(r["freq_hz"], r["dev_pct"]) for r in rows], f"5 V range, {label}", orange, "s"))
    for pairs, name, color, marker in series:
        f, d = pick(pairs)
        ax.plot(f, d, color=color, lw=2, marker=marker, ms=6, mec="white", mew=1.5, zorder=3, label=name)
        at = [i for i, x in enumerate(f) if x <= band]
        if at:
            i = at[-1]
            low = d[i] < -3
            ax.annotate(f"{d[i]:+.1f}% at {f[i] / 1000:g} kHz", (f[i], d[i]),
                        xytext=(-8, -16) if low else (-8, 8), textcoords="offset points",
                        fontsize=9, color=ink, ha="right")
    every = [v for pairs, *_ in series for x, v in pairs if x <= fmax and not math.isnan(v)]
    lo = 3 * math.floor(min(every + [-3]) / 3) - 0.01
    ax.set_xscale("log")
    ax.xaxis.set_major_locator(FixedLocator([100, 200, 500, 1000, 2000, 4000, 10000]))
    ax.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"{x / 1000:g} k" if x >= 1000 else f"{x:g}"))
    ax.xaxis.set_minor_locator(FixedLocator([]))
    ax.set_xlim(90, fmax * 1.1)
    ax.set_ylim(lo, 3)
    ax.yaxis.set_major_locator(FixedLocator(range(math.ceil(lo), 4, 3)))
    ax.yaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{v:+.0f}%" if v else "0"))
    ax.grid(axis="y", color=grid, lw=0.8, zorder=0)
    ax.tick_params(colors=ink2, labelsize=9, length=0)
    ax.set_xlabel("frequency, Hz", color=ink2, fontsize=9)
    ax.set_ylabel("reading vs 100 Hz", color=ink2, fontsize=9)
    ax.set_title("XDM1241, AC volts, 5 V range: frequency response", loc="left",
                 color=ink, fontsize=12, pad=34)
    ax.text(0, 1.02, "~0.9 V RMS sine from a Mac's headphone output (taken as flat). Each point is the\n"
            "range's median of 6 readings over SCPI, against its own reading at 100 Hz.",
            transform=ax.transAxes, fontsize=7.5, color=ink2)
    ax.legend(loc="lower left", frameon=False, fontsize=8.5, labelcolor=ink)
    fig.tight_layout()
    fig.savefig(path, metadata={"Software": None}, facecolor="white")
    plt.close(fig)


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
    ap.add_argument("meter", nargs="?", help="the Link's host name (e.g. openowon-xxxx.local) or a serial port")
    ap.add_argument("--from", dest="saved", help="judge (and plot) a saved run's CSV instead of sweeping")
    ap.add_argument("--freqs", default=",".join(str(f) for f in DEFAULT_FREQS),
                    help="comma-separated Hz; the first is the reference")
    ap.add_argument("--readings", type=int, default=6, help="MEAS? per range and frequency")
    ap.add_argument("--level", type=float, default=0.9, help="tone amplitude, 0-1 of full scale")
    ap.add_argument("--player", default="afplay", help="command that plays a WAV file")
    ap.add_argument("--limit", type=float, default=1.0, help="PASS within this many percent")
    ap.add_argument("--band", type=float, default=4000, help="judge up to this frequency, Hz")
    ap.add_argument("--out", default=str(ROOT / f"results/ac-sweep-{dt.datetime.now():%Y%m%d-%H%M}.csv"))
    ap.add_argument("--compare", help="an earlier run's CSV, shown alongside")
    ap.add_argument("--plot", help="also draw the result as this PNG (needs matplotlib)")
    ap.add_argument("--label", help="this run's name in the plot (default: the meter's version)")
    ap.add_argument("--compare-label", default="before", help="--compare's name in the plot")
    a = ap.parse_args(argv)
    if (a.meter is None) == (a.saved is None):
        ap.error("give a meter to sweep, or --from a saved run")
    freqs = [float(x) for x in a.freqs.split(",") if x.strip()]
    if not freqs or min(freqs) <= 0 or max(freqs) > 20000:
        ap.error("frequencies must be within 0-20000 Hz")
    if not 0 < a.level <= 1:
        ap.error("--level is 0-1")
    before = load_compare(a.compare) if a.compare else None
    label = a.label or "this run"
    if a.saved:
        rows = load_rows(a.saved)
    else:
        meter, player = Meter(a.meter), Afplay(a.level, a.player)
        said = []
        rows = sweep(meter, player, freqs, a.readings, say=lambda m: (said.append(m), print(m)))
        if rows is None:
            return 2
        label = a.label or said[0].removeprefix("meter: ")
    rows, ok = summarize(rows, a.limit, a.band)
    print(table(rows, before))
    if not a.saved:
        write_csv(a.out, rows)
    if a.plot:
        plot(a.plot, rows, label, before, a.compare_label, a.band, a.limit)
    print(f"{'PASS' if ok else 'CHECK'}: within {a.limit}% up to {a.band:g} Hz."
          + ("" if a.saved else f" Saved {a.out}") + (f" Plot: {a.plot}" if a.plot else ""))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
