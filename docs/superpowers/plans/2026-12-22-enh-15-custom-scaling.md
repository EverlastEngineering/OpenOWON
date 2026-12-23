# E15 — Custom scaling (m x + b) and a unit of your own

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §4 "Custom Linear Scaling (mx + b) & Sensor Units"
**Issue:** [`docs/issues/E15-custom-scaling.md`](../../issues/E15-custom-scaling.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

Scale the reading by a multiplier and an offset, and give it a unit, so
the meter reads in engineering units:

    value' = m x value + b

with the unit written as text. The presets in the idea are just triples:

| Preset | m | b | Unit |
| --- | --- | --- | --- |
| 0.1 Ω shunt | 10 | 0 | A |
| 0.01 Ω shunt | 100 | 0 | A |
| LM35 | 10 | 0 | °C |
| 4–20 mA loop | 6.25 | -25 | % |

## What is there already

- The MATH key's modes, with their own settings (the dB reference is a
  captured value; the dBm reference is a chosen impedance).
- The display pipeline, where a mode can change the number *and* the
  unit (dBm shows "dBm", and the graph follows it).

## The design

**The mode.** A new MATH mode, SCALE, with three settings: the
multiplier, the offset, and the unit.

**The arithmetic** goes in the measure layer, beside the existing dB and
dBm maths, and it applies to the *displayed* value: the scaling is the
last thing before the screen, so the graph, the statistics and the
recording all show the scaled numbers (which is what the owner wants: a
log of amperes, not of volts).

**The order of operations** has to be written down, because it changes
the numbers:

    raw counts -> calibration -> REL -> scaling (m x + b) -> display

REL before the scaling means the owner nulls the *raw* measurement (which
is right for a shunt: the offset is in amps before the scale... hmm, no:
for a shunt the offset is in volts and the scale multiplies it, so REL
before the scaling is right). Scaling before REL would make REL work in
scaled units. The plan takes REL first, and says so.

**The unit.** A fixed list, because the meter has no keyboard
(decision [0030](../../logs/0030-every-value-is-edited-with-the-arrow-keys.md)):
A, mA, W, °C, °F, PSI, BAR, RPM, %, and OFF (no unit). The unit string
has to be short: the column's value box is 92 px wide.

**The multiplier and the offset** are edited with the arrows, at a step
that suits their size. The multiplier needs a wide range (0.001 to 1000),
so it gets a **modal with a list of the useful multipliers** (×1, ×10,
×100, ×1000, and the inverse ones) — or a step row of its own. The
simplest useful set, and the one the presets use: ×1, ×10, ×100, ×1000.
The offset is a number in the *scaled* unit, edited in steps of the
scaled unit's own resolution.

**The presets.** A modal with the four triples above, each named. A preset
sets all three at once.

**The keys.** The MATH key's cycle gains SCALE (OFF → STATS → dBm → dB →
SCALE), and the mode's settings get a sub-menu of their own, opened from
the MATH key's press on SCALE — the pattern the Buzz sub-menu uses.

**What it does not do.** It does not scale the *input* (the meter's
calibration is untouched); it scales the number that is shown.

## The work

1. `meas_scale(value, m, b)` in the measure layer, and the call in the
   display path (after REL, before the unit).
2. The mode: m, b, the unit index, and the preset list.
3. The MATH key's cycle, and the mode's sub-menu (Scale / Offset / Unit /
   Presets / Back — the enhancements file's layout).
4. The settings record, and the SCPI names.

## The tests

- A 1.234 V reading with m = 10, b = 0 shows 12.34 A.
- A 4 mA reading with m = 6.25, b = -25 shows 0.00 %.
- The graph, the statistics and the recording show the scaled numbers.
- REL still works and is applied before the scaling.

## The risks

- **The step for the multiplier.** A multiplier of 0.001 to 1000 edited
  in ×10 steps is twenty presses each way; a list of the useful ones is
  better, but then an unusual scale cannot be set. A step row of its own
  (like the Buzz's Step) is the general answer.
- A wrong unit string is a trap: the number says "12.34 A" and the owner
  believes it.

## On the meter

**T-SCALE**: a 250 mV shunt drop with the 0.1 Ω preset (×10, A): the
meter reads 2.50 A. Then the 4–20 mA preset with a 4 mA input: 0.00 %,
and with a 20 mA input: 100.00 %.

## Open questions

1. Is the multiplier a list of the useful ones, or a free step (with a
   step row)?
2. Does REL apply before or after the scaling? (The plan says before.)
3. Does the scaling apply to the recorded data and the SCPI reply, or
   only to the screen?
