# E11 — Null the test leads, and estimate the wire length

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §4 "Lead-Resistance Null & 'Cable Length' Estimator"
**Issue:** [`docs/issues/E11-lead-null-wire-length.md`](../../issues/E11-lead-null-wire-length.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

Two things on the resistance screen:

- **ZERO LEADS** — one press, and the lead resistance is taken as zero.
- **WIRE** — with the gauge set (22 AWG), the reading gives an estimate
  of the wire's length.

## What is there already

- A manual lead trim: Utility → **RTD LEADS**, a number the owner edits
  with the arrow keys, subtracted from the ohms reading.
- REL, which already captures the present reading as an offset — the same
  idea as a lead null, but per session and not stored.
- The ohms ranges, down to 200 Ω.

## The design

**The null.** A new row in the resistance screen's column — or, since the
column is busy, in a **ZERO/REL sub-menu** that takes the column while it
is open, as the enhancements file proposes:

    Zero | Wire | Gauge | Clear | Back

The ZERO row captures the present reading as the lead offset. The CLEAR
row puts it back to zero. The offset is subtracted from every ohms
reading, exactly as RTD LEADS is today — so the two are alternatives:
RTD LEADS is a stored number, the null is a captured one. The null should
probably *replace* RTD LEADS rather than fight it, so the Utility row
becomes the way to type a number and the null the way to capture one.

**The wire length.** With the gauge known, length = resistance / (ohms
per metre). The table (typical values, copper):

| AWG | Ω/m | AWG | Ω/m |
| --- | --- | --- | --- |
| 14 | 0.253 | 20 | 0.0332 |
| 16 | 0.159 | 22 | 0.0209 |
| 18 | 0.0999 | 24 | 0.0132 |
| 26 | 0.00829 | | |

(ρ = 0.0175 Ω·mm²/m, so Ω/m = 0.0175 / (AWG area in mm²).)

The length is shown on the second line, in metres or feet — the RANGE key
switches the unit, as everywhere else.

**The limits, said out loud.** The estimate is only as good as the
gauge: 22 AWG and 24 AWG differ by 58%, so a wrong gauge gives a badly
wrong length. And the resistance has to be measured on a length that is
long enough to matter (a 1 m lead of 22 AWG is 0.021 Ω, which the meter
resolves, but a 10 cm lead is 0.002 Ω, which it does not).

**The keys.** The sub-menu above, with the GAUGE row opening a modal
(14 to 26 AWG).

**What it does not do.** It does not locate a break in the wire (that
needs a known-good length and a comparison — a different feature), and it
does not measure the wire's insulation.

## The work

1. The captured lead offset: a field, applied to the ohms reading beside
   RTD LEADS, and a CLEAR.
2. The AWG table and the length arithmetic, in the measure layer.
3. The sub-menu: Zero, Wire (the length on the second line), Gauge, Clear.
4. The settings record (the gauge, and whether the offset is stored).

## The tests

- With the probes shorted, ZERO captures 0.12 Ω, and a 100 Ω resistor
  then reads 99.88 Ω.
- CLEAR puts it back.
- With the gauge at 22 AWG and 0.021 Ω measured, the length reads 1 m.
- The gauge change moves the length by the ratio of the table.

## The risks

- **A captured offset is only valid for the leads as they are** (the same
  leads, the same contacts). A stored offset that goes stale is worse
  than none, so the null should probably not survive a power cycle.
- The length estimate is rough; it must not look precise. "≈ 1.0 m" with
  a tilde, not "1.00 m".

## On the meter

**T-LEADS**: short the probes and press ZERO: the reading goes to 0.000 Ω.
Measure a 100 Ω resistor: 99.88 Ω. Press CLEAR: 100.00 Ω again. Then
measure a 1 m run of 22 AWG with the gauge set: about 1 m.

## Open questions

1. Does the null survive a power cycle?
2. Is the length in metres, feet, or both (the RANGE key switches)?
3. Does the wire estimate belong on the second line of the ohms screen,
   or only when the Wire row is on?
