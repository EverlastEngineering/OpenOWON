# E08-watts-constant — Feature: watts from a fixed voltage or a fixed load

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: watts from a fixed voltage or a fixed load

**Labels:** enhancement

---

**What it would do**

Lock in a known voltage (12.0 V) or a known load (8 Ω), and the meter
shows real watts on the second line while it measures the other half of
the pair: P = V²/R with the current measured, or P = V·I with the voltage
measured.

**Why**

From the XDM1241 feature list: "in dual-line mode, let the user lock in a
fixed known voltage (like 12.0V) or fixed load resistance (8Ω), and use
live current or voltage measurements to display real-time Watts on the
second line".

**What the firmware already has**

- The **power mode** (B21): with DC volts and DC current in the dual
  display, the second line is the real power, measured on both sides
  (`app_power_on()`, `lib/app/app.c`).
- The dual display, and the energy, charge and time counters that hang
  off it.

**What it would take**

- A **constant**: a fixed voltage or a fixed resistance the owner sets,
  and the arithmetic to go with it.
- A row in the power mode's own settings (the mode already has a settings
  list, so it has a place for them).

**Open questions**

- Does it replace the power mode's two measurements, or sit beside them
  (the real power *and* the computed power)?
- Which constant, and where is it set: in the power mode's menu, or in
  the Utility menu?
- What about AC power (watts, not VA)?

**Related**

- The power mode (B21), `docs/features.md`, and the energy counters.
