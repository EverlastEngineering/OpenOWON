# E02-settling-chime — Feature: a chime when the reading settles

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a chime when the reading settles

**Labels:** enhancement

---

**What it would do**

A soft double-chirp the moment a reading stops moving: within a tolerance
the owner sets (say ±2 counts) for about half a second. The reading stays
live — this is a "it has settled, you can look now" signal, not a hold.

**Why**

From the XDM1241 feature list: "probing noisy nodes or waiting for large
filter capacitors to finish charging without staring at dancing digits".

**What the firmware already has**

- The stability detector: the auto-hold counts how long a reading has been
  steady and beeps when it holds (`autohold()`, `lib/app/app.c`).
- A two-tone beep style already exists (`SND_TWOTONE`, `lib/app/sound.h`),
  so "a soft double-chirp" is a style, not a new sound path.

**What it would take**

- A sound event of its own (`SND_SETTLE`), fired by the same stability
  counter the auto-hold uses, but without the hold.
- A switch, and a tolerance the owner sets.
- It must stay quiet where a beep already means something: continuity,
  and the alarm.

**Open questions**

- Should it be a switch in the Utility menu, or an entry in an audio
  settings modal?
- What tolerance: the auto-hold's, or the owner's own?

**Related**

- Auto-hold (B15), which freezes the reading once it is steady.
