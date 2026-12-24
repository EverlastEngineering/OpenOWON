# Image space: 9 KB free on upstream/main — and the two levers that give 33 KB

*Draft GitHub issue. Sizes are `text+data` from `arm-none-eabi-size` on the
linked images, against the 184,320-byte app region (18 × 10,240 B packs at
`0x08002800`–`0x0802F7FF`; a 19th pack would reach `0x08030000`, where the
data log starts).*

Labels: `enhancement`, `flash`, `performance`

---

## The problem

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

## Where the six options of #6 stand

**A, B, C and E are already merged** into `upstream/main`, and are inside the
175,108 bytes above: A `-flto` (#7), B powers of ten from a table (#22),
C the measurement maths and the data log at `-Os` (#23), E the simulated
front end's noise without `cos()` (#24).

**D and F are not merged.** D is the big one and it is written: Bob's branch
`submit/space-d` (commit `f741f6c`). F is the lever nobody has taken.

## D: fonts stored packed, unpacked as drawn — 24,456 bytes, same pixels

Both fonts, not just the labels:

| font | now | packed | method |
|---|---|---|---|
| stock reading font (font 4) | 15,456 | **3,066** | column-major bitstream as run lengths, one byte a run |
| label fonts (4 sizes) | 31,586 | **19,192** | each row XORed onto the row above, 4-bit codes (`0 n` for n+1 zeros, 1–15 literal) |

Unpacked row by row as it is drawn; rows above the band are unpacked, not
drawn. 394 bytes of unpacker, no static RAM, 536 bytes more stack on the
deepest draw path.

**Verified here, independently of the author:**

- `pio test -e native`: **524 test cases, all pass** (including the new
  unpack-pixels-identical tests)
- **all 67 simulator screens byte-identical** to `upstream/main` (`make sim`,
  BMP comparison)
- **all 24 UI renders byte-identical** to `upstream/main` (`make ui`, BMP
  comparison)
- `pio run -e xdm1241-ui`: **150,652 bytes, 33,668 free**

## F: `-Os` for the image, `-O2` where it draws — 8,760 bytes, same drawing

Implemented on this branch. The image is built at `-Os` (the platform appends
it, so the last `-O` wins), and only the drawing code is put back to `-O2`:

- `lib/ui/ui.c` and `lib/display/lcd.c` ask for `-O2` through their
  `library.json`, with `scripts/hot-o2.py` as the library's extra script: the
  `-O2` is appended after the platform's `-Os`, and only in `xdm1241-ui` (the
  other images never draw, so `-Os` there is smaller and just as fast).
- `app_render` keeps `-O2` through an `optimize("O2")` attribute
  (`APP_HOT_DRAW`), because LTO re-optimises the image at the link's `-Os`;
  the attribute survives that. It drives the band loop and the frame hash
  (300 KB a frame).

| image | upstream | this branch | saved | free |
|---|---|---|---|---|
| `xdm1241-ui` | 175,108 | **166,348** | **8,760** | **17,972** |
| `xdm1241` | 155,404 | 155,404 | 0 | 28,916 |
| `xdm1241-serial` | 157,444 | 157,444 | 0 | 26,876 |
| `xdm1241-panel` | 176,104 | 176,104 | 0 | 8,216 |
| `xdm1241-bench` | 159,128 | 159,128 | 0 | 25,192 |
| `xdm1241-dumper` | 2,552 | 2,552 | 0 | 181,768 |

The drawing code is unchanged in quality: `fb_text` is 556 bytes in both
builds, and the image with the `-O2` carve-out is 1,184 bytes larger than the
same tree built entirely at `-Os`, which is the `-O2` code.

**Not yet checked on the meter.** Bob measured the same shape of change on
the meter (147–150 ms a frame, the same as the `-O2` build), but this
implementation is new and the redraw time should be confirmed on the meter
before it is adopted.

## The alternative measured here: 2bpp label fonts (dominated by D)

Quantising the label fonts from 4 bits per pixel to 2 (four grey levels):

| build | text+data | free | pixels |
|---|---|---|---|
| `upstream/main` | 175,108 | 9,212 | as today |
| **D (packed, lossless)** | **150,652** | **33,668** | **identical** |
| 2bpp label fonts (lossy) | 151,524 | 32,796 | max alpha error 4 of 15 |

**D is 872 bytes smaller *and* lossless, so 2bpp is dominated**: it costs
fidelity and saves less. It is kept on the `feature/flash-budget` branch with
the measurements for the record.

2bpp looked attractive because **70.4 % of label-font pixels are already 0 or
15**, and the remaining 29.6 % spread over 14 mid-range values, so four
levels lose little — but D keeps all sixteen for free, because the run-length
coding already removes the redundancy.

Other encodings measured on the label fonts (31,586 B today):

| encoding | bytes | note |
|---|---|---|
| 4bpp (today) | 31,586 | |
| 2bpp raw | 15,866 | four levels, lossy |
| 1bpp raw | 8,034 | binary, jaggier |
| 4bpp + whole-glyph RLE | 17,695 | decoder needed |
| 2bpp + whole-glyph RLE | 14,604 | decoder needed |
| 1bpp + whole-glyph RLE | 10,638 | decoder needed |
| 4bpp + per-row RLE | 18,302 | |
| 2bpp + per-row RLE | 15,432 | |

## Negative results (recorded so they are not retried)

- **Glyph subsetting is dead**: only 4 of 98 glyphs are unused.
- **Removing float printf** (`-Wl,-u,_printf_float`): appears to save 4,760
  bytes — **but it is broken**. `lib_a-nano-svfprintf.o` carries a weak
  undefined `w _printf_float`, so it resolves to address 0 and `%f` would call
  address 0 on the meter. `%f` is used in 52 places, including
  `readout_value_ex()`. **Do not take this win.**
- **All `-Os` (F1 in #6) is not worth it**: 8,592 bytes, but the screens take
  **68–84 % more cycles** (measure screen 57 → 96 ms, trend graph 101 → 186
  ms). F's carve-out keeps the drawing at `-O2` and gives up 1,184 bytes of
  that saving.
- **Menu/modal code is not the main offender**: `draw_screen` 4,752,
  `menu_value` 1,712, `menu_adjust` 1,544, `screen_plot_ex` 812,
  `screen_measure` 556, `screen_menu_ex` 484, `draw_buzz_modal` 372,
  `buzz_modal_apply` 160, `buzz_modal_key` 156, `buzz_modal_index` 106.
  Reusable menu code would help, but not by tens of kilobytes.
- **A "More"/second-row button costs no settings bytes** if it is a view over
  existing settings, but it does cost flash (new screen state, draw path, key
  handler) and 92 px of the 480 px rail width (`RAIL_W 92`), or a modal over
  the reading area (the existing modal is 210 px at x=176).
- **RAM, not flash**: the UI image carries the simulator's 19,200-byte band
  buffer (`lib/sim/sim_board.c`) in `.bss`, unused on the real board. It is
  19.2 KB of the meter's 48 KB SRAM — worth reclaiming if RAM ever binds, but
  it costs no flash.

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
2. Land **F** (this branch): 8,760 bytes, drawing code unchanged; confirm the
   redraw time on the meter.
3. With ~41 KB free, decide the settings-record layout and the "More"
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
