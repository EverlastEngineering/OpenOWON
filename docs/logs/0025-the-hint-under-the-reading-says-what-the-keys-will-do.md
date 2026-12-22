# 0025 — The hint under the reading says what the keys will do

**Date:** 2026-12-22
**Feature:** B64, Buzz (the DC volts threshold alarm)

## Decision

While the Buzz submenu is up, the area under the reading carries a
**three-line key hint**, one line per key that acts on the selected row:

```
  [^]   raise threshold
  [RANGE]  mV / V
  [v]   lower threshold
```

On the Step row the first and third lines read "raise step" and "lower
step". The keys are drawn as little pictures of the panel's own keys —
a triangle for the arrows, the word RANGE in a box for the Range key —
and the text beside them is in the accent colour. The bar graph is not
drawn while the hint is up: the space belongs to the hint.

The hint is part of the view (`app_view_t.hint[3][32]`, `hint_on`), so
the panel layer draws it without knowing what it means.

## Why

The owner's words: "when on a menu item that can use the Range and arrow
hard keys, we need a way to signify that. So when we're in the buzz sub
menu, We should show something to denote WHAT the arrows and Range will
do given whatever is selected (eg thres or step), and make it part of a
standard around the interface."

and: "It would be really cool to have a bitmap made that emulates the
look of the physical buttons so we can easily see them."

The submenu's rows act differently — the threshold row takes the arrows,
the Step row takes the arrows through its modal — and a row that changes
what the keys do has to say so. The pictures are what the owner asked
for: the panel has three arrow keys down its right-hand side and a
RANGE key under the screen, and a picture of a key is read faster than
a sentence about a key.

The hint is a standard, not a Buzz special: any submenu whose rows take
the arrows or the Range key fills the same three lines.

## Consequences

- The hint takes the place of the sub-lines (MIN/MAX/AVG and the rest)
  and of the bar graph while a submenu is up.
- The hint is three lines at y = 160, 184 and 208: the space between the
  reading and the footer.
