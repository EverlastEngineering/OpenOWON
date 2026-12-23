when Buzz is selected as the f5 function, f5 is blank on every screen except VDC because we built it that way. We need to formulate a plan to allow it to be more agnostic so it will easily work on all screens. many have different units of measure and possibly need different scales. Ideally we'd keep a table of the steps range, the unit, and anything else we need to reuse the code across all the screen but reuse code, just looking up the specifics for each screen.

---

**The plan is written** (decision
[0038](../../logs/0038-the-buzz-alarm-on-every-screen.md), 2026-12-23).
In short:

- The threshold becomes **per function**, a uint32 in that function's own
  base unit (millivolts, microamps, ohms, nanofarads, hertz, tenths of a
  degree), with a table of the eight functions that have an alarm.
- The ladder becomes **one table of six decades**, applied to each
  function's own unit.
- The threshold's text uses the **reading's own formatter**
  (`readout_value_ex()` and `readout_unit()`), so there is one set of
  unit rules, not two.
- The alarm compares the reading and the threshold in the **same unit**,
  with no conversion.
- The settings record grows from 65 to **96 bytes of 112**. The store's
  record size does not change (it cannot: the CRC would fail on every
  existing meter's settings).
- The old record migrates: its one threshold becomes the DC-volts
  threshold, and the other seven functions get their defaults.

**Three things are still the owner's to decide:** the default threshold
for each of the seven new functions, whether AC volts and AC current
share the DC threshold, and whether the frequency screen gets an alarm at
all.

The code is not touched until the plan is agreed.

