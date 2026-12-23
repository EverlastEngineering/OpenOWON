# E15-custom-scaling — Feature: custom scaling (m x + b) and a unit of your own

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: custom scaling (m x + b) and a unit of your own

**Labels:** enhancement

---

**What it would do**

Scale the reading by a multiplier and an offset, and give it a unit, so
the meter reads in engineering units:

    value' = m x value + b

with the unit written as text. The presets in the idea are just triples:

- a 0.1 Ω shunt → 10.000 A (m = 10, b = 0, unit "A")
- an LM35 → 10.00 °C/V (m = 10, b = 0, unit "°C")
- a 4–20 mA loop → 0–100 % (m = 6.25, b = -25, unit "%")

**Why**

From the XDM1241 feature list: "instantly turn a 0.1Ω shunt resistor into
an Ammeter, a 4–20mA industrial sensor into PSI/Litres, or a thermistor
into °C/°F right on the main screen without doing mental math".

**What the firmware already has**

- The MATH key's modes, with their own settings (the dB reference is a
  captured value; the dBm reference is a chosen impedance).
- The app's display pipeline, where a mode can change the number *and* the
  unit (dBm shows "dBm", the graph follows it).

**What it would take**

- A mode with a multiplier, an offset and a unit string (the unit is
  short: the column's value box is 92 px wide).
- The presets: a list of (m, b, unit) triples, chosen from a modal.
- The arithmetic in the measure layer, and the unit in the display.

**Open questions**

- Does the scaling apply before or after REL, and before or after the
  calibration?
- Is the unit a fixed list (A, mA, W, °C, °F, PSI, BAR, RPM, %) or free
  text? Free text is not possible: the meter has no keyboard, so the unit
  must be picked from a list.
- Does it apply to the graph, the statistics and the recording, or only to
  the big reading?

**Related**

- The MATH key's modes, `docs/features.md`; the graph and the recording,
  which both follow the displayed value.
