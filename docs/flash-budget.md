# Image space: 9 KB free on upstream/main — and a 24 KB win already written

*Draft GitHub issue. Sizes are `text+data` from `arm-none-eabi-size` on the
linked `xdm1241-ui` images, against the 184,320-byte app region.*

Labels: `enhancement`, `flash`, `performance`

---

## The problem

The `xdm1241-ui` app region is **184,320 bytes** (18 × 10,240 B packs,
`0x08002800`–`0x0802F7FF`). A 19th pack is not possible: it would reach
`0x08030000`, where the data log starts. The stock records at `0x0803D800`+
are never erased, so they are not candidates either.

| build | text+data | free in region |
|---|---|---|
| `upstream/main` (acfb38f, 0.2.5) | 175,108 | **9,212** |
| `feature/buzz-per-function-threshold` | 179,772 | **4,548** |

The per-screen Buzz threshold alarm (`0038a`) cost **4,664 bytes** on its own
and left 4.5 KB.

Where the ~175 KB goes:

| bucket | bytes | share |
|---|---|---|
| fonts | 47,042 | 26.8 % |
| app (`lib/app`) | 44,372 | |
| uncategorised | 43,353 | |
| libc / libgcc / libm float+printf | 19,386 | |
| lib layers (store, scpi, datalog, keypad, …) | 10,511 | |
| HAL | 4,290 | |
| font glyph tables | 3,762 | |
| string tables | 2,707 | |

Blocked behind this budget: the per-screen Buzz work, a "More"/second-row menu
paradigm, and the Fluke/Keithley-inspired enhancement list
(`docs/enhancements.md` §4 — commit `db8d295`, branches
`feature/enhancements-review` / `backup/enhancements-review`, plus
`docs/enhancements-review.md` and 18 files in `docs/issues/`, E01–E15 and
BUG-1/2 — which is **not** on `main`).

## What already landed, and what is left

Of the six options in #6, **A, B, C and E are already merged** into
`upstream/main` and are in the 175,108 bytes above:

| option | what | PR |
|---|---|---|
| A | `-flto` for the UI image | #7 |
| B | powers of ten from a table, no `pow()` | #22 |
| C | measurement maths and the data log at `-Os` | #23 |
| E | simulated front end's noise without `cos()` | #24 |

**D (fonts stored packed, unpacked as drawn) and F (`-Os`, drawing at `-O2`)
are not merged.** D is the big one, and it is written: Bob's branch
`submit/space-d` (commit `f741f6c`), 24 KB smaller with the same pixels.

## D: fonts stored packed, unpacked as drawn

Both fonts, not just the labels:

| font | now | packed | method |
|---|---|---|---|
| stock reading font (font 4) | 15,456 | **3,066** | column-major bitstream as run lengths, one byte a run |
| label fonts (4 sizes) | 31,586 | **19,192** | each row XORed onto the row above, 4-bit codes (`0 n` for n+1 zeros, 1–15 literal) |

Unpacked row by row as it is drawn; rows above the band are unpacked, not
drawn. The unpacking code is 394 bytes, no static RAM, 536 bytes more stack on
the deepest draw path.

**Verified here, independently of the author:**

- `pio test -e native`: **524 test cases, all pass** (including the new
  unpack-pixels-identical tests)
- **all 67 simulator screens byte-identical** to `upstream/main`
  (`make sim`, BMP comparison)
- **all 24 UI renders byte-identical** to `upstream/main` (`make ui`, BMP
  comparison)
- `pio run -e xdm1241-ui`: **150,652 bytes, 33,668 free**

So D is worth **24,456 bytes** and loses nothing.

## The alternative measured here: 2bpp label fonts

A second route to the same wall, worked out here and implemented on the
`feature/flash-budget` branch: quantise the label fonts from 4 bits per
pixel to 2 (four grey levels instead of sixteen).

| build | text+data | free in region | pixels |
|---|---|---|---|
| `upstream/main` | 175,108 | 9,212 | as today |
| **D (packed, lossless)** | **150,652** | **33,668** | **identical** |
| 2bpp label fonts (lossy) | 151,524 | 32,796 | max alpha error 4 of 15 |

**D is 872 bytes smaller *and* lossless**, so 2bpp is dominated: it costs
fidelity and saves less. It is kept here only as a measured alternative.

The reason 2bpp looked attractive: **70.4 % of label-font pixels are already
0 or 15**, and the remaining 29.6 % spread over 14 mid-range values, so
quantising to four levels is cheap in quality — but D keeps all sixteen for
free, because the run-length coding already removes the redundancy.

Other encodings measured on the label fonts (31,586 B today):

| encoding | bytes | note |
|---|---|---|
| 4bpp (today) | 31,586 | |
| 2bpp raw | 15,866 | lossless? no — four levels |
| 1bpp raw | 8,034 | binary, jaggier |
| 4bpp + whole-glyph RLE | 17,695 | decoder needed |
| 2bpp + whole-glyph RLE | 14,604 | decoder needed |
| 1bpp + whole-glyph RLE | 10,638 | decoder needed |
| 4bpp + per-row RLE | 18,302 | |
| 2bpp + per-row RLE | 15,432 | |

## F: `-Os` for the image, `-O2` where it draws

Measured on 0.2.3 in #6: all `-Os` saves **8,592 bytes** but makes the screens
**68–84 % slower** (measure screen 57 → 96 ms a frame, trend graph 101 → 186
ms), nearly all of it in `lib/ui/ui.c`, `lib/display/lcd.c` and the band loop
in `app_render`. F builds those three at `-O2` and the rest at `-Os`:
**6,584 bytes saved, drawing unchanged** (measure screen still 4,109,877
cycles a frame). It needs `scripts/hot-o2.py`, a PlatformIO build middleware,
plus an attribute for `app_render`. Not started yet — that is the one lever
nobody has taken.

*(An earlier draft of this note quoted "11–15 KB" for `-Os`. That was measured
on a different base without the drawing-code carve-out and is not comparable
to F; the numbers above, with the cycle cost, are the ones to use.)*

## Negative results (recorded so they are not retried)

- **Glyph subsetting is dead**: only 4 of 98 glyphs are unused.
- **Removing float printf** (`-Wl,-u,_printf_float`): appears to save 4,760
  bytes — **but it is broken**. `lib_a-nano-svfprintf.o` carries a weak
  undefined `w _printf_float`, so it resolves to address 0 and `%f` would call
  address 0 on the meter. `%f` is used in 52 places, including
  `readout_value_ex()`. **Do not take this win.**
- **Menu/modal code is not the main offender**: `draw_screen` 4,752,
  `menu_value` 1,712, `menu_adjust` 1,544, `screen_plot_ex` 812,
  `screen_measure` 556, `screen_menu_ex` 484, `draw_buzz_modal` 372,
  `buzz_modal_apply` 160, `buzz_modal_key` 156, `buzz_modal_index` 106.
  Reusable menu code would help, but not by tens of kilobytes.
- **A "More"/second-row button costs no settings bytes** if it is a view over
  existing settings, but it does cost flash (new screen state, draw path, key
  handler) and 92 px of the 480 px rail width (`RAIL_W 92`), or a modal over
  the reading area (the existing modal is 210 px at x=176).

## Also blocked by the same budget

- **A second settings record** for per-screen thresholds and future settings.
  The current settings page is 4 KB (`0x0803B800`–`0x0803C7FF`);
  `0x0803C800`–`0x0803CFFF` (saved readings) and `0x0803D000`–`0x0803D7FF`
  (OWON state) are the remaining candidates below the untouchable stock area.
  Feasibility and a compressed encoding for thresholds are open questions in
  `0038a` §6b.

## Next steps

1. Land **D** (Bob's `submit/space-d`): 24,456 bytes, same pixels, verified
   above.
2. Then **F**: the last unclaimed lever, 6,584 bytes, no drawing cost.
3. With ~27 KB free, decide the settings-record layout and the "More"
   paradigm, and land the Buzz work.

## Reference: side-by-side renders

Rendered with `tools/uidump`; PNG, at 1:1 and 3× zoom. These are from the
**2bpp** build, kept to show what the alternative looks like; D's output is
pixel-identical to `upstream/main` by construction.

| screen | 1:1 | zoom |
|---|---|---|
| measurement | `docs/screens/flash-budget/side-measure.png` | `docs/screens/flash-budget/zoom-digits.png` |
| menu | `docs/screens/flash-budget/side-menu.png` | `docs/screens/flash-budget/zoom-unit.png` |
| plot | `docs/screens/flash-budget/side-plot.png` | — |
