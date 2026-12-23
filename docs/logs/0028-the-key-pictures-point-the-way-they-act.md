# 0028 — The key pictures point the way they act, and RANGE fits its box

**Date:** 2026-12-23
**Feature:** B64, Buzz (the DC volts threshold alarm)
**Refines:** the hint in [0025](0025-the-hint-under-the-reading-says-what-the-keys-will-do.md)

## Decision

The pictures in the hint under the reading are corrected:

- the picture beside **raise threshold** is an **up** arrow, and the one
  beside **lower threshold** a **down** arrow, each pointing the way it
  acts;
- the word **RANGE** is drawn inside its own box: the box is
  `APP_BUZZ_HINT_BOX_W` (56 px) wide, and the word is 49 px at scale 1.

## Why

Both pictures were drawn the wrong way round. `buzz_key_pic()` built the
triangle from the top row down, so kind 0 — the up arrow — came out with
its **widest** row at the bottom: a down arrow. Kind 1 came out with the
widest row at the top: an up arrow. The two were swapped, so the hint
said "raise threshold" above a **down** arrow and "lower threshold" below
an **up** arrow. A picture that points the other way is worse than no
picture: it tells the owner to press the wrong key.

The RANGE box was 40 px wide and the word is 49 px, so the word ran out
of its box on both sides and sat on the frame around it.

Both were found by **rendering** the simulator's screenshot
(`build/sim-50-buzz-menu.png`), not by reading the code. The unit test
that came with the hint checked the *strings* in the view, never the
pixels: a wrong picture passed every test there.

## Consequences

- `buzz_key_pic()` draws the triangle from the point down, so kind 0
  (the up arrow) grows downwards from its tip.
- The hint's box width is a constant, `APP_BUZZ_HINT_BOX_W`, shared by
  the drawing and the test.
- `test_buzz_hint_key_pictures` reads the framebuffer: it counts the
  accent pixels in each box, checks that the arrow's tip is a
  single-pixel row and its head the widest one, and checks that the tip
  is above the head for the up arrow and below it for the down arrow.
- The bench card's step 6 now names the arrows and the box.
