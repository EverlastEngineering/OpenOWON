# E04 — A live-voltage alarm in ohms mode

**Date:** 2026-12-22
**Status:** proposed — **an experiment first**, waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §2 "Live-Voltage Alarm in Continuity / Resistance Mode"
**Issue:** [`docs/issues/E04-live-voltage-alarm.md`](../../issues/E04-live-voltage-alarm.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it would do

In resistance and continuity mode, warn — with a distinct sound — when a
voltage is present on the probes. Measuring resistance on a live circuit
is how meters, and the things they are connected to, get damaged.

## What is there already

- The ohms path reads the AFE's ADC through its constant-current source
  (`meas_ohm()`, `lib/measure/`), so the conversion is available in ohms
  mode.
- The AFE's register map and the ohms path: `docs/analog-frontend.md`,
  `docs/measurement.md`.

## The experiment (this comes before any code)

On the meter, in ohms mode:

1. Put a known voltage (1 V, 5 V, 12 V) across the probes, through a high
   resistance (100 kΩ, 1 MΩ), and watch the ohms reading and the raw
   conversion (`MEAS?` and the DIAG commands). Record how far the reading
   moves, and whether the movement is proportional to the applied
   voltage.
2. Repeat with the voltage **negative**.
3. On the low ranges (200 Ω, 2 kΩ) with a low applied voltage, where the
   constant current is biggest.
4. In continuity mode: is the conversion readable at all while the gate
   is on, and does a voltage on the probes change what the gate sees?

The result decides the plan:

- **The shift is measurable and separable** → an alarm is possible in
  firmware: the equivalent voltage is estimated from the reading's offset
  from what the resistance alone would give, and the alarm fires above a
  threshold.
- **The shift is not separable** → the answer is that this needs hardware
  (a switched input, as a Fluke 117 does), and the issue closes with that
  finding, which is worth knowing.

## The design (if the experiment says yes)

**The rule.** In ohms mode, compare the measured value with the value the
resistance alone would give. The difference is the voltage's effect. The
alarm fires when the equivalent voltage is above a threshold (say 1 V),
and it uses a **different sound** from the continuity beep (the alarm
sound, `SND_ALARM`), because it is a warning, not a result.

**The keys.** The threshold is a Utility row (it is a safety limit, not a
per-function mode), and the whole thing can be switched off there too.

**The display.** A badge beside the reading — `⚡ LIVE` — and the reading
itself is left alone (it may be nonsense while a voltage is present; the
badge is the message).

**What it does not do.** It does not try to measure the voltage properly
while in ohms mode: the ohms path is not a voltmeter.

## The work

1. The experiment, and its write-up in `docs/measurement.md`.
2. The estimator, in the measure layer, with the calibration of the ohms
   path in mind.
3. The alarm, the badge, the setting.

## The tests

- The simulated AFE: a voltage on the probes in ohms mode (the simulator's
  model needs the extra input — `lib/sim/`).
- No alarm with an unpowered circuit; an alarm with 5 V on the probes.

## The risks

- **False alarms** are the worst outcome: a meter that cries wolf in ohms
  mode gets ignored, and then it is useless. The threshold has to be
  conservative.
- The reading in ohms mode with a voltage on it is *wrong*, and the owner
  may trust it. The badge has to be impossible to miss.

## On the meter

**T-LIVE**: on an unpowered board, the meter is quiet in ohms mode; with
5 V across the probes, it warns. Then check that a long, high-impedance
wire into a live circuit does **not** warn (the false-positive case).

## Open questions

1. What threshold? 1 V is a guess.
2. Does it also apply to the diode mode?
3. If the experiment fails, is a hardware note (the mod in
   `docs/backlog.md`) the right outcome instead?
