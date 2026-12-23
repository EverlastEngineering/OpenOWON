# E03-polarity-tones — Feature: a different tone for a negative reading

*Draft for the upstream issue tracker (<https://github.com/halucinatedhex/OpenOWON>).
The repository allows blank issues (`.github/ISSUE_TEMPLATE/config.yml`), so
a feature request is a plain issue. Title, labels and body to paste:*

**Title:** Feature: a different tone for a negative reading

**Labels:** enhancement

---

**What it would do**

A positive reading and a negative reading sound different: a crisp high
beep for `+`, a lower double-blip for `-`. Then, probing blind, you know
from the sound alone whether the leads are reversed.

**Why**

From the XDM1241 feature list: "instantly knowing if your leads are reversed
or if you accidentally hit a negative rail while probing blindly".

**What the firmware already has**

- The beep styles include a two-tone and a double (`lib/app/sound.h`), so
  both tones exist.
- The app knows the sign of every reading, and the sound layer is handed
  the event (`app_sound()`, `lib/app/app.c`).

**What it would take**

- A sound event that carries the sign, so the tone can differ.
- A setting: off, or on for the alarm (the Buzz threshold alarm is the
  natural place for it: over a limit is one tone, under it another).

**Open questions**

- Does it apply to the continuity beep, the alarm, or both?
- Two tones, or one tone and one double-blip?

**Related**

- The Buzz threshold alarm (B64) and its sign rule (`±` or `+` only).
