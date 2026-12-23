# E02 — A chime when the reading settles

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §1 "Stability / Settling Chime"
**Issue:** [`docs/issues/E02-settling-chime.md`](../../issues/E02-settling-chime.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

A soft double-chirp the moment a reading stops moving: within a tolerance
for about half a second. The reading stays live — this says "it has
settled, you can look now", it does not hold anything.

## What is there already

- The stability detector: the auto-hold counts how long a reading has been
  steady and beeps when it holds (`autohold()`, `lib/app/app.c`).
- A double-tone beep style (`SND_TWOTONE`, `lib/app/sound.h`).
- The sound settings: pitch, volume, style, attack, release, glide,
  pattern.

## The design

**The rule.** The chime fires when the reading has been within a
tolerance of its previous value for N consecutive updates, and it fires
**once** — it re-arms when the reading moves again by more than the
tolerance. The auto-hold's detector already computes "steady"; this is the
same counter, with its own fire-once edge.

**The tolerance.** The auto-hold's tolerance is a fraction of the reading
(plus a floor in counts). The chime uses the same rule, so it agrees with
what the meter already calls steady. The owner can turn the tolerance up
or down — or, for a first cut, use the auto-hold's own and add a setting
later.

**The sound.** A new sound event, `SND_SETTLE`, played with the *double*
pattern and the *soft* style by default, so it is never mistaken for the
continuity beep. It uses the owner's beep volume, and the owner's pitch
(so a quiet chime is a quiet chime).

**The keys.** A switch in the Utility menu (one row: SETTLE CHIME, ON/OFF)
and, if the owner wants it in a key, a slot in the F5 shortcut's modal.
The chime is a *setting*, not a mode, so the Utility menu is the right
home — the same as BEEP PITCH.

**What it does not do.** It does not hold the reading (that is auto-hold),
and it stays quiet in continuity, where the beep already means something.

## The work

1. The sound event `SND_SETTLE`, and the "double, soft" default.
2. The detector: reuse the auto-hold's steady counter, with a fired flag
   that clears when the reading moves.
3. The Utility row, the setting in the record, and the SCPI name
   (`SYST:SETT settle_chime`).

## The tests

- A steady reading chimes once, and not again.
- A reading that moves past the tolerance re-arms it.
- Continuity never chimes.
- The chime is off by default.

## The risks

- **It fires on a reading that is steady because nothing is connected.**
  The auto-hold already has a "is this a real measurement" test (a reading
  below a fraction of full scale is not); the chime should use it.
- It must not fire while the meter is ranging or changing function.

## On the meter

**T-CHIME**: on a 5 V supply, the chime fires once as the reading settles
and then is quiet. On a supply with 50 mV of ripple, it should not fire
repeatedly. On an open input, it should not fire at all.

## Open questions

1. Does the owner want a tolerance of their own, or the auto-hold's?
2. Should it be a Utility row, or in the audio settings?
3. Should the chime be silent in AC, where the reading is already an RMS?
