# E06 — Auto-hold on contact, and re-arm by itself

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §2 "Auto-Zero / Auto-Hold on Probe Contact"
**Issue:** [`docs/issues/E06-auto-hold-on-contact.md`](../../issues/E06-auto-hold-on-contact.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

The moment the probes leave an open circuit and touch a live one, the
meter notices. When the reading settles, it freezes on screen with a beep.
Lift the probes and it clears and re-arms by itself.

## What is there already

- Auto-hold (B15): it watches for a steady reading, freezes it and beeps
  (`autohold()`, `lib/app/app.c`).
- The "below the floor" test (`meas_below_floor()`), which knows when a
  reading is too small to be real.
- The over-range test, which knows when a reading is too large.

## The design

**The contact event.** The meter has to tell three states apart: *open*
(nothing connected), *touching but not settled* (the reading is moving),
and *settled* (the reading is steady and real). The auto-hold already
knows "steady and real"; what is missing is "open".

**Open, per function.**

| Function | Open reads | Test |
| --- | --- | --- |
| DC volts | a small, noisy value | below a floor of the range |
| AC volts | below the floor | already exists (`meas_below_floor()`) |
| Ohms | over range | the existing over-range test |
| Capacitance | a small value | below a floor |
| Current | a small value | below a floor |
| Temperature | the probe's own reading | not applicable |

So the open test is "the reading is below a floor of the range" for
everything except ohms (over range). The floor exists in the measure
layer (`meas_below_floor()`) but is used only in AC today.

**The sequence.** Open → contact (the reading leaves the open state) →
settle (the reading is steady) → hold (the reading freezes, the beep
sounds). Lift the probes → the reading returns to open → the hold clears
and the meter re-arms. That last step is the one auto-hold deliberately
does not do today (a held reading outlives the probes, so the owner can
read it after lifting the probes) — so this feature is a **different
mode**, not a change to auto-hold.

**The keys.** A mode with its own key (the auto-hold is on the HOLD key
today, which cycles Run → Hold → Auto-hold). This would be a fourth
state: "CONTACT". Or a setting in the Utility menu that changes what
auto-hold does — which would break the existing behaviour, so: a separate
mode.

**What it does not do.** It does not change auto-hold's own behaviour, and
it does not work in continuity (where the beep already says everything).

## The work

1. The open test, per function, in the measure layer.
2. The state machine (open → contact → settled → held → open), beside the
   auto-hold's.
3. The HOLD key's fourth state, and the display's marker.
4. The simulator: a scenario that opens and closes the probes.

## The tests

- A steady reading with the probes open: no hold.
- The probes touch a source: the reading settles, the meter holds it and
  beeps.
- The probes lift: the hold clears and the meter re-arms.
- In continuity: nothing happens.

## The risks

- **A floating probe is not "open" in every function.** In DC volts the
  input is 10 MΩ and the reading is a small noisy value whose size
  depends on the surroundings; the floor has to be set from measurements,
  not from theory.
- A reading that settles *while* the probes are open (a quiet node) would
  hold a meaningless value. The "real measurement" test (a reading below
  a fraction of full scale is not real) has to be applied, as auto-hold
  does.

## On the meter

**T-CONTACT**: with the probes in the air, the meter shows no hold; touch
them on a 5 V source: it holds at 5.0000 V with a beep; lift them: the
hold clears. Repeat in ohms mode (open reads over range).

## Open questions

1. Which functions get it first? Volts and ohms are the easy ones.
2. Does the held value stay after the probes lift (as auto-hold's does),
   or clear at once? The idea says clear.
3. Is "auto-zero" (zeroing on contact) part of this, or a separate idea?
