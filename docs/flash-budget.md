# Image space: 51 KB free — how the UI image went from 9 KB to 51 KB

*Sizes are `text+data` from `arm-none-eabi-size` on the linked images,
against the 184,320-byte app region (18 × 10,240 B packs at
`0x08002800`–`0x0802F7FF`; a 19th pack would reach `0x08030000`, where the
data log starts).*

Labels: `enhancement`, `flash`, `performance`

---

## The whole picture

| step | branch | xdm1241-ui | free |
|---|---|---|---|
| start | `upstream/main` (acfb38f) | 175,108 | 9,212 |
| the reading font as run lengths | PR #47 (`submit/space-digits`) | 162,888 | 21,432 |
| the image at `-Os`, the drawing at `-O2` | PR #48 (`submit/space-f`) | 154,172 | 30,148 |
| the SCPI number parser is ours | `feature/scpi-number-parser` | 149,228 | 35,092 |
| the plot's axis label needs no logarithm | `feature/plot-label-no-log` | 153,064 | 31,256 |
| the label fonts at 2 bits per pixel | `feature/fonts-2bpp-labels` | 138,508 | 45,812 |
| **all of it together** | `feature/space-stack-all` | **132,456** | **51,864** |

The first two rows are Bob's (issue #6's options D and F); the rest are
ours, each on its own branch.

`xdm1241-panel` is the largest image (142,056 bytes) because it carries the
HAL test patterns; the pin-free and console-only images are the smallest.

## PR #47: the reading font stored as run lengths

The big digits of the reading are stored as run lengths, 3,066 bytes
instead of 15,456, and drawn straight from the runs — whole vertical lines
instead of testing every pixel, so the reading also draws a little faster.
The pixels stay the same: new tests compare every glyph with its original
bitmap, whole and half size, in strips at every position.

The label fonts stay as they are, which leaves room for the 2-bit label
fonts below.

## PR #48: the image at `-Os`, the drawing at `-O2`

The UI image was the one built at `-O2`; it is now built at `-Os` like the
others, except the code that runs for every band of every frame: `ui.c`,
`lcd.c` and `app_render`. The other images stay byte-identical.

**The trade-off:** whole screens take 2–4 ms longer to draw (the measuring
screen 116.4 → 120.4 ms, the trend graph 193.3 → 195.7 ms). Changed digits,
what you see most of the time, take the same within half a millisecond.

Building everything at `-Os` would save 1.7 KB more, but the measuring
screen would take 58 ms longer (50 %).

`scripts/hot-o2.py` sets `-O2` for the two drawing files, and
`scripts/test_hot_o2.py` fails the build if it stops working.

## Ours: five changes, five branches

### 1. `feature/scpi-number-parser` — no `strtod` in the image (−4,944 bytes)

`strtod` was used in exactly one place, `scpi_parse_number()`, and it
dragged newlib's `strtod` and `__gethex` into every image: **4,210 bytes**
for one call site.

The replacement keeps the digits as an exact integer and applies the
exponent through a table of exact powers of ten, so the value is within an
ULP or two of `strtod()`'s. `test_scpi` compares the two over a set of
arguments and over 2,000 random ones, and checks that both accept and
reject the same strings. INF and NAN are kept. One difference: a
hexadecimal float (`0x10`) is refused, where `strtod` would have read it as
16 — SCPI has no hexadecimal numbers.

### 2. `feature/plot-label-no-log` — a label needs no logarithm (−1,108 bytes)

`snprint_f()` asked libm for `log10f(span)` to decide how many decimals
the trend graph's axis label gets. The span's decimal exponent is found by
scaling instead. The 67 simulator screens are byte-identical.

### 3. `feature/band-buffer-with-panel` — 19,200 bytes of RAM back

The 480 × 20 × 2 buffer the app draws into is the meter's own
(`lib/hal/hal.c`), not the simulator's: the simulator's copy is not in the
device build. But every image carried it, including the pin-free and
console-only ones that never draw, and the chip has 48 KB of SRAM. It is
now allocated only when `HAL_LCD_ENABLED`.

### 4. `feature/fonts-2bpp-labels` — the label fonts at 2 bits per pixel (−15,664 bytes)

The label fonts (31,586 bytes) are quantised from 4 bits per pixel to 2:
four pixels to a byte, the first pixel in the high bits, the four levels
0, 5, 10 and 15 of the 0..15 the blender mixes with.

Why two bits is enough: **70.4 % of the label-font pixels are already 0 or
15**, and the remaining 29.6 % spread over 14 mid-range values. Against the
old 4bpp data the worst pixel is off by 4 of 15, every pixel is within 5
and the mean error is under 1; the glyph metrics, advances and ordering do
not change.

`scripts/make-label-font.py` emits the 2bpp form directly, and
`scripts/convert-label-font.py` re-packs the committed header without the
Liberation fonts (they are not in the repository).

### 5. `feature/bench-scpi-num` — a check for the number parser

`./scripts/bench-check.py <port> scpi-num`: one value spelled seven ways
must pick the same range, ten rubbish arguments must be refused with an
error and change nothing. **17 of 17 PASS on the meter, 2026-12-24.**

## What is left, and why it stays

| what | bytes | why it stays |
|---|---|---|
| `dtoa` and the `%f` path | ~5,300 | 52 call sites format readings with `%f`. A purpose-built formatter would remove newlib's, but every reading would have to move to it at once (the linker keeps `dtoa` if any `%f` remains). |
| libm's `log`/`log10` | ~1,500 | the dB reading. `test_meas` holds it to **1e-9 dB** of `log10()`, and a polynomial over 16 decades cannot reach that in less code than libm's. |
| libm's `exp` | ~900 | the type-K thermocouple polynomial. |
| the soft-float double helpers | ~2,800 | the FPU is single-precision only (FPv4-SP-D16) and the measurement maths is double: the calibration factors need it. |

After all of this the image's bulk is **the app's own code (about 120 KB)**,
which is where a "More"/second-row menu and the per-screen Buzz work would
pay, not in libraries.

## Negative results (recorded so they are not retried)

- **Glyph subsetting is dead**: only 4 of 98 glyphs are unused.
- **Removing float printf** (`-Wl,-u,_printf_float`): appears to save 4,760
  bytes — **but it is broken**. `lib_a-nano-svfprintf.o` carries a weak
  undefined `w _printf_float`, so it resolves to address 0 and `%f` would
  call address 0 on the meter. `%f` is used in 52 places, including
  `readout_value_ex()`. **Do not take this win.**
- **All `-Os`** (F1 in #6) saves 1.7 KB more than PR #48 but makes the
  screens take 68–84 % more cycles (measure screen 57 → 96 ms, trend graph
  101 → 186 ms).
- **Menu/modal code is not the main offender**: `draw_screen` 4,752,
  `menu_value` 1,712, `menu_adjust` 1,544, `screen_plot_ex` 812,
  `screen_measure` 556, `screen_menu_ex` 484, `draw_buzz_modal` 372,
  `buzz_modal_apply` 160, `buzz_modal_key` 156, `buzz_modal_index` 106.
  Reusable menu code would help, but not by tens of kilobytes.
- **A "More"/second-row button costs no settings bytes** if it is a view over
  existing settings, but it does cost flash (new screen state, draw path, key
  handler) and 92 px of the 480 px rail width (`RAIL_W 92`), or a modal over
  the reading area (the existing modal is 210 px at x=176).
- **The QR code library is not in the image** (the LDF drops it).

## Also blocked by the same budget

- **A second settings record** for per-screen thresholds and future settings.
  The current settings page is 4 KB (`0x0803B800`–`0x0803C7FF`);
  `0x0803C800`–`0x0803CFFF` (saved readings) and `0x0803D000`–`0x0803D7FF`
  (OWON state) are the remaining candidates below the untouchable stock area.
  Feasibility and a compressed encoding for thresholds are open questions in
  `0038a` §6b.
