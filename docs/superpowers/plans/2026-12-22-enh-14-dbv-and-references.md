# E14 — dBV, dBu, and 4 Ω / 8 Ω references

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §4 "dBm / dBV Audio & RF Level Readout"
**Issue:** [`docs/issues/E14-dbv-and-references.md`](../../issues/E14-dbv-and-references.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

Three additions to the maths that are already there:

- **dBV** — 20·log₁₀(V), the level relative to 1 V.
- **dBu** — dBV relative to 0.775 V.
- **4 Ω and 8 Ω** in the dBm reference list, for speaker outputs.

## What is there already

- **dBm** (`meas_dbm()`, `lib/measure/meas.c`) with a reference impedance
  the owner picks: 50, 75, 93, 110, 124, 125, 135, 150, 250, 300, 500,
  600, 800, 900, 1000, 1200 and 8000 Ω. So 50 Ω and 600 Ω are already
  there; 4 Ω and 8 Ω are not.
- **dB relative to a reference** (the MATH key's dB mode), and a REL
  capture in dB.
- The MATH key's cycle: STATS, dBm, dB.

## The design

**The three units.**

| Unit | Meaning | Formula |
| --- | --- | --- |
| dBm | power relative to 1 mW | 10·log₁₀(V²/R · 1000) |
| dBV | voltage relative to 1 V | 20·log₁₀(V) |
| dBu | voltage relative to 0.775 V | 20·log₁₀(V / 0.775) |

dBu is dBV shifted by 2.14 dB; it is the same number with a different
zero. dBm with a 600 Ω reference is dBu for the same voltage (0.775 V
into 600 Ω is 1 mW), so the existing maths already covers the pro-audio
case — dBu is there for the 600 Ω reference *and* for the cases where the
owner does not want to think in ohms.

**Where the unit lives.** The MATH key's cycle is OFF → STATS → dBm → dB.
Two options:

- **A separate unit row** in the Utility menu, beside **dBm REFERENCE**:
  dBm / dBV / dBu. Then the MATH key's dBm mode shows the unit the owner
  picked.
- **A unit row inside the MATH mode's own settings** — the mode has no
  settings list today (the Utility menu holds them).

The first is simpler and matches the menu the owner already knows. The
second puts the setting where it is used. The plan takes the first, and
notes the second as the alternative.

**The references.** The list is stored as an index into
`meas_dbm_rref[]`, so **adding at the end is safe** and inserting in the
middle would move the stored values of every owner who has set one. So:
4 Ω and 8 Ω go at the end of the array (they are out of order already —
the list follows the front end's own order), and the settings record's
version does not have to move. If the owner wants them in numeric order,
the list has to be re-sorted and the record's version has to move — a
migration for every owner. The plan says: **append, do not sort**.

**What it does not do.** It does not add AC power (watts against VA).

## The work

1. `meas_dbv()` and `meas_dbu()` in `lib/measure/`, and the unit in the
   app's display path (the unit string beside the reading).
2. 4 Ω and 8 Ω appended to `meas_dbm_rref[]`.
3. The Utility row for the unit, and the setting in the record.
4. The SCPI: `CALCulate:DBM:REFerence` takes the new values; a unit
   command, or a setting name.

## The tests

- 1 V reads 0.00 dBV.
- 0.775 V reads 0.00 dBu.
- 1 V into 8 Ω reads +9.03 dBm (1 W into 8 Ω is +9.03 dBm).
- The existing dBm values are unchanged (the reference list did not
  move).

## The risks

- **Changing the reference list's order** would silently change every
  owner's stored setting. Appending is the safe way.
- dBV of a negative voltage is undefined; the meter must show what it
  shows today for dBm of a negative reading.

## On the meter

**T-DBV**: a 1.000 V sine reads 0.00 dBV; 0.775 V reads 0.00 dBu; the
same 1 V into 8 Ω reads +9.03 dBm with the 8 Ω reference chosen.

## Open questions

1. Does the unit row go in the Utility menu, or in the MATH mode's own
   settings?
2. Does the owner want the reference list sorted by value (at the cost of
   a settings migration)?
3. Should dBV and dBu be in the MATH key's cycle as separate modes, or
   one dB mode with a unit setting?
