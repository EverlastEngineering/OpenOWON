# 0018 — The Sign row reads SIGN, with ± or + as its value

**Date:** 2026-12-22
**Feature:** B64, the DC volts threshold alarm
**Refines:** the polarity row in [0004](0004-polarity-defaults-to-magnitude.md)

## Decision

The submenu's polarity row is labelled **Sign**, and its value is the
rule itself:

| Value | Meaning |
| --- | --- |
| **±** | a reading of either sign counts (the magnitude rule, the default) |
| **+** | only a positive reading counts |

The measure screen's Buzz key uses the same glyph in front of the
threshold: "±10.5V" or "+10.5V".

## Why

The owner's sketch had "+/-" as the *label* and "False" as the value, and
offered to be convinced otherwise — "I can be easily convinced to change
the +/- button to Sign, etc, so if you feel it is ambiguous then call it
out and propose something new".

It is ambiguous: as a label, "+/-" does not say what the boolean means.
False could mean "a negative reading does not count" (the magnitude rule)
or "only negative readings count" — the opposite. And the word form,
"MAGNITUDE", is 116 px wide, too wide for the 80 px value box.

Putting the *glyph* in the value removes the ambiguity: the value is the
rule, not a word about it, and it is the same glyph the measure screen
puts in front of the threshold. The owner then learns one thing — `±`
means either sign — and it is true in both places.

If the glyph proves too terse on the panel, the alternative is the words
"ANY" / "POS".

## Consequences

- The setting's stored value is unchanged (magnitude / positive only); only
  how it reads changes.
- The two states are a toggle, so this row never opens the value-selector
  modal ([0017](0017-the-value-selector-modal.md)).
