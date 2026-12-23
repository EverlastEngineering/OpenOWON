# E14-dbv-and-references — Feature: dBV, dBu, and 4 Ω / 8 Ω reference impedances

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: dBV, dBu, and 4 Ω / 8 Ω reference impedances

**Labels:** enhancement

---

**What it would do**

Three additions to the maths that are already there:

- **dBV** — 20·log₁₀(V), the level relative to 1 V.
- **dBu** — dBV relative to 0.775 V.
- **4 Ω and 8 Ω** in the dBm reference list, for speaker outputs.

**Why**

From the XDM1241 feature list: "essential for audio amplifier, guitar
pedal, and ham radio hobbyists ... with user-selectable reference
impedances (50Ω for RF, 600Ω for pro audio, 4Ω/8Ω for speaker outputs)".

**What the firmware already has**

- **dBm** (`meas_dbm()`, `lib/measure/meas.c`) with a reference impedance
  the owner picks from a list of seventeen: 50, 75, 93, 110, 124, 125,
  135, 150, 250, 300, 500, 600, 800, 900, 1000, 1200 and 8000 Ω. So 50 Ω
  and 600 Ω are already there, and 4 Ω and 8 Ω are not.
- **dB relative to a reference** (the MATH key's dB mode), with a REL
  capture in dB.
- The MATH key's cycle: STATS, dBm, dB.

**What it would take**

- dBV and dBu in `lib/measure/` (a few lines each), and a unit row in the
  MATH mode's settings.
- Two more entries in the reference list, and the list's order (it is
  stored as an index, so adding entries at the end is safe; inserting in
  the middle would move the stored values — the record's version may need
  to move too).

**Open questions**

- Where does the unit live: a row in the Utility menu beside
  **dBm REFERENCE**, or a choice inside the MATH key's own settings?
- Should the reference list be sorted (it is not: 93, 110, 124, 125, 135
  is the order the front end uses) or by value?

**Related**

- The dB and dBm maths in `docs/measurement.md`, and the MATH key in
  `docs/features.md`.
