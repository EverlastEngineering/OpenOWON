# E10 — The ghost-voltage warning

**Date:** 2026-12-22
**Status:** proposed — **bench data first**, waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §4 "LoZ Ghost-Voltage Warning"
**Issue:** [`docs/issues/E10-ghost-voltage.md`](../../issues/E10-ghost-voltage.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it would do

Warn that a wire which reads "live" is probably only picking up capacitive
coupling: a `? GHOST` badge beside the reading.

## What is there already

- The range, and the reading at each range.
- Manual ranging (the RANGE key), so the meter can read the same point on
  two ranges.
- The DC volts ranges: 500 mV, 5 V, 50 V.

## The heuristic, and why it might work

A **driven** source reads the same on two ranges, because the meter's
input impedance (10 MΩ) is the same on both, and the only thing that
changes is the resolution.

A **capacitively coupled** ghost is a divider. The coupling capacitance
and the meter's input resistance make one divider; the meter's 500 mV
range presents a much lower impedance (a fraction of an ohm) than the
50 V range, so the ghost reads roughly a tenth of the value on the higher
range.

So: read the same point on two ranges, and if the reading changes by
more than the resolution allows, the source is not driving the input.

## The experiment (this comes before any code)

On the meter, in DC volts:

1. A **driven** source (a 5 V supply, and a 1.2 V node on a running
   circuit) read on the 500 mV, 5 V and 50 V ranges. Record the three
   readings. They should agree (within the resolution).
2. A **ghost**: a long unconnected wire, held near the supply, and a
   floating probe near a live node. Record the three readings. They
   should differ by roughly the range ratio.
3. The **hard cases**: a high-impedance node in a real circuit (which
   reads a small value *and* is capacitively coupled), and a long wire
   from a distant supply. These are the false positives the warning must
   not produce.

The result decides the plan: if the two cases are separable by the range
comparison, the warning is possible; if the hard cases are
indistinguishable, the honest answer is that firmware cannot tell them
apart, and the finding is worth writing down anyway.

## The design (if the experiment says yes)

**The rule.** The meter reads on two ranges (the one it is on and one
other), compares, and if the readings differ by more than the resolution
allows, it shows `? GHOST`. The comparison is on the *same* point in
time, so the reading has to be taken twice — which the owner sees as a
brief pause.

**The keys.** A switch, off by default, in the Utility menu, and possibly
a threshold row (how much difference counts).

**The display.** A badge beside the reading. It must be quiet: a badge
that appears on every reading is noise.

**What it does not do.** It does not lower the meter's input impedance —
that is a hardware change (a switched 200 Ω shunt, as a Fluke 117 does),
and it would change the readings.

## The work

1. The experiment, and its write-up (a new section in
   `docs/measurement.md`).
2. The comparison: read on two ranges, compare, allow for the resolution.
3. The badge, the switch.

## The tests

- (The simulator cannot model the coupling; this is a bench-only feature
  until it is.) The comparison's arithmetic is testable with injected
  readings.

## The risks

- **False positives are the failure mode**: a warning that appears on a
  real circuit trains the owner to ignore it.
- Reading on two ranges takes time (a range change and a settling), and
  the owner sees the meter hesitate.
- The coupling depends on the wire, the environment and the probe — the
  heuristic may be right on the bench and wrong in the wild.

## On the meter

**T-GHOST**: a floating probe near a 5 V supply reads about a volt; the
same probe on the supply reads 5.0000 V. The warning appears on the
first and not on the second. Then the hard case: a high-impedance node in
a running circuit — no warning unless the data says it is safe.

## Open questions

1. Which range pair?
2. How long does the meter take to do the two readings, and is that
   acceptable?
3. Is the warning worth it if the false-positive rate is above a few per
   cent?
