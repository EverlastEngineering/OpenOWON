# 0015 — The Buzz key shows the threshold, not "On"

**Date:** 2026-12-22
**Feature:** B64, the DC volts threshold alarm
**Supersedes:** the button's value states in [0001](0001-f2-becomes-the-beep-button.md)

## Decision

On the measure screen in DC volts the Buzz key shows:

| State | Value |
| --- | --- |
| the alarm is off | **Off** |
| the alarm is armed | the threshold, with the sign prefix the Sign row sets: **+10.5V** (positive only) or **±10.5V** (either sign) |

There is no "On" state and no "SET" state.

## Why

The owner's words: "When the buzzer is active, the main screen will not
show 'on' but rather it will show the threshold value, like this '+5.1V'
or '+-10.5V'".

It is also the more useful thing to show: on a pinout the number that
matters is the threshold you armed, not the word "On". The alarm's own
state is still visible — a threshold is shown only when the alarm is
armed — and "Off" says the other half.

The sign prefix carries the polarity rule into the reading itself, so the
one glyph tells the owner what the alarm will do: `±10.5V` sounds for
either sign, `+10.5V` only for a positive one.

## Consequences

- The value box is 80 px. "±1000.0V" is 83 px at the value size, so the
  extreme case is drawn one size smaller (61 px) — the renderer already
  does this. The owner flagged the character count as a separate matter.
- The armed state is no longer a word on the measure screen, so the
  submenu's Buzz row is where it is turned on and off.
