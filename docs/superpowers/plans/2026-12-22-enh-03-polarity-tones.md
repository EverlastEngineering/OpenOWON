# E03 — A different tone for a negative reading

**Date:** 2026-12-22
**Status:** proposed — waiting for the owner's order
**From:** [`docs/enhancements.md`](../../enhancements.md), §1 "Polarity-Distinct Beeps"
**Issue:** [`docs/issues/E03-polarity-tones.md`](../../issues/E03-polarity-tones.md)
**Decisions:** [`docs/logs/`](../../logs/README.md)

## What it does

A positive reading and a negative reading sound different: a crisp high
beep for `+`, a lower double-blip for `-`. Probing blind, the owner knows
from the sound alone whether the leads are reversed.

## What is there already

- The beep styles include a two-tone and a double (`lib/app/sound.h`).
- The app knows the sign of every reading, and the sound layer is handed
  the event (`app_sound()`, `lib/app/app.c`).
- The Buzz alarm (B64) already has a sign rule (`±` or `+` only).

## The design

**The rule.** A sound event that carries the sign. The simplest form: the
alarm event takes a polarity, and the sound layer plays a different shape
for each: the owner's pattern for `+`, and the double pattern for `-`.

**Where it applies.** Two places, and the owner chooses:

- **The Buzz alarm**: over the limit is one tone, under it another. That
  needs the alarm to know which side of the threshold it is on, which it
  does not keep today (it keeps "sounding", not "which side").
- **The continuity beep**: not really — continuity has no sign.

So the first cut is the alarm, and the sign rule in the Buzz sub-menu
grows a third state: `±` (either sign, one tone), `+` (positive only),
`-` (negative only) — and, with the new setting on, `DUAL` (a different
tone for each sign). That last one is what the idea asks for, and it
replaces the sign rule rather than sitting beside it: the sign rule says
*which* signs count, the dual tone says *how* they sound.

**The keys.** The Buzz sub-menu's **Sign** row gains a fourth entry, so it
becomes a modal (four choices need a list — the same rule the VIEW and
SPEED keys follow). Or the dual tone is a separate row. The plan says:
the Sign row becomes a modal with `± | + | - | ± DUAL`.

**What it does not do.** It does not change the continuity beep, and it
does not change the pitch of the alarm: the shape of the sound changes,
not its pitch, so the owner's beep settings keep working.

## The work

1. The alarm event carries a polarity (the app keeps which side of the
   threshold it is on).
2. The sound layer plays the double pattern for the other sign.
3. The Buzz sub-menu's Sign row becomes a modal with the four choices; the
   setting in the record grows a byte.
4. SCPI: the sign setting's value list, and `VOLTage:BUZZ:SIGN` if the
   command family grows one.

## The tests

- A positive reading above the threshold sounds the owner's pattern; a
  negative one sounds the double.
- The `+` and `-` rules still behave as they do (the sign rule decides
  *whether* it sounds; the tone decides *how*).
- The Buzz sub-menu's Sign row lists four choices, and the modal's
  selection follows.

## The risks

- The alarm's own state: it keeps "sounding", so the side has to be
  remembered from the reading, not from a flag that can go stale.
- A double-blip for a negative reading must not be mistaken for the
  continuity beep's pattern.

## On the meter

**T-TONE**: with the Buzz armed at 5 V, a 5.1 V reading sounds one tone
and a -5.1 V reading sounds the other, with the dual tone on. The
continuity beep is unchanged.

## Open questions

1. Does the dual tone replace the sign rule, or sit beside it?
2. Is the second tone the *double* pattern, or a lower pitch?
3. Does it apply to the settling chime (E02) as well?
