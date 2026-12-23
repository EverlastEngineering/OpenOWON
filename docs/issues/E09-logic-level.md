# E09-logic-level — Feature: a logic-level readout (HIGH / LOW / FLOAT)

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a logic-level readout (HIGH / LOW / FLOAT)

**Labels:** enhancement

---

**What it would do**

In DC volts, pick a logic family (1.8 V, 3.3 V, 5 V) and the meter says
**HIGH**, **LOW** or **FLOAT** beside the reading: the meter becomes an
instant logic probe.

**Why**

From the XDM1241 feature list: "turning the meter into an instant logic
probe" — handy when the point of the measurement is the logic level and
not the volts.

**What the firmware already has**

- The DC volts reading, with its range and its resolution.
- The "below the floor" test (`meas_below_floor()`), which knows when a
  reading is too small to be real — AC uses it for the LOW badge today.
- The status line beside the reading, where a badge belongs.

**What it would take**

- A table of logic families and their thresholds (1.8 V CMOS, 3.3 V LVTTL,
  5 V TTL), with the thresholds the family actually specifies (a logic
  input is HIGH above V_IH and LOW below V_IL, and the band between them
  is the interesting part).
- A **FLOAT** test: an unconnected probe reads a small, noisy value
  through the meter's 10 MΩ input. The app's noise floor and the
  "below the floor" machinery are the starting point, but the DC case has
  to be worked out.
- A display: a badge beside the reading, in the theme's accent colour.

**Open questions**

- Are the thresholds the family's V_IH/V_IL, or a single mid-point?
- How is FLOAT decided: below a floor, or "not stable"?
- Does it apply to AC volts, or only DC?

**Related**

- The LOW badge in AC (issue #71), which is the same idea for a different
  threshold.
