# E11-lead-null-wire-length — Feature: null the test leads, and estimate the wire length

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: null the test leads, and estimate the wire length

**Labels:** enhancement

---

**What it would do**

Two things on the resistance screen:

- **ZERO LEADS** — one press, and the lead resistance is taken as zero.
- **WIRE** — with the gauge set (22 AWG), the meter's resistance reading
  gives an estimate of the wire's length.

**Why**

From the XDM1241 feature list, after the Keithley DMM6500: bench meters
let you null the leads, and some go further and turn milliohms into metres
of wire.

**What the firmware already has**

- A manual lead trim: Utility → **RTD LEADS**, a number the owner types in
  with the arrow keys, applied to the ohms reading.
- REL, which already captures the present reading as an offset — the same
  idea as a lead null, but per session and not stored.
- The ohms ranges, down to 200 Ω (and lower on some boards).

**What it would take**

- A one-tap capture: store the present reading as the lead offset, and a
  CLEAR that puts it back to zero. That is REL, stored.
- An AWG table: ohms per metre for the common gauges (14 to 26 AWG), and
  the length = resistance / (ohms per metre), shown on the second line.
- The gauge chosen from a modal, as the layouts suggest.

**Open questions**

- Does the lead null apply to every ohms range, or only the low ones (a
  0.12 Ω offset is meaningless on the 2 kΩ range)?
- Is the length estimate worth the complexity, given that the meter
  cannot tell 22 AWG from 24 AWG without the gauge being set?
- Does the null survive a power cycle (a setting) or not (a session)?

**Related**

- Utility → RTD LEADS, and REL, in `docs/features.md`.
