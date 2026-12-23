# E06-auto-hold-on-contact — Feature: auto-hold when the probes touch, and re-arm by itself

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: auto-hold when the probes touch, and re-arm by itself

**Labels:** enhancement

---

**What it would do**

Detect the moment the probes leave an open circuit and touch a live one.
When the reading settles, freeze it on the screen with a beep. Lift the
probes and the meter clears and re-arms by itself, ready for the next
point.

**Why**

From the XDM1241 feature list: "detect when the leads leave open-circuit
and touch a live circuit. Once the reading settles, automatically freeze
the value on screen with a quick beep, then clear and re-arm the moment
you lift the probes."

**What the firmware already has**

- Auto-hold (B15): it watches for a steady reading, freezes it and beeps
  (`autohold()`, `lib/app/app.c`). It re-arms when a *different* stable
  reading arrives, and it holds when the probes come off.
- The "below the floor" test, which knows when a reading is too small to
  be real (used in AC today).

**What it would take**

- The **contact** event: what "open" looks like in each function — over
  range in ohms, a small noisy value in volts, a small value in
  capacitance — and a test that says "the probes are off something".
- The re-arm: clearing the hold when the probes lift, which auto-hold
  deliberately does *not* do today (a held reading outlives the probes).

**Open questions**

- Which functions can do it reliably? Volts and ohms look feasible;
  capacitance and frequency may not be.
- Should it replace the HOLD key's behaviour, or sit beside it?
- Does a "zero" on contact (auto-zero) come with it?

**Related**

- Auto-hold (B15), `docs/features.md`.
