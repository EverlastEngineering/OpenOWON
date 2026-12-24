# Image space: 39 KB free — the packed fonts, and what else was left

*Sizes are `text+data` from `arm-none-eabi-size` on the linked images,
against the 184,320-byte app region (18 × 10,240 B packs at
`0x08002800`–`0x0802F7FF`; a 19th pack would reach `0x08030000`, where the
data log starts).*

Labels: `enhancement`, `flash`, `performance`

---

## Where the space went

| build | text+data | free in region |
|---|---|---|
| `upstream/main` (acfb38f, 0.2.5) | 175,108 | 9,212 |
| `submit/space-d` (Bob, `f741f6c`): fonts packed | 150,652 | 33,668 |
| **this branch**: packed fonts + the items below | **144,640** | **39,680** |

The per-screen Buzz threshold alarm (`0038a`) cost 4,664 bytes on its own and
had left 4.5 KB.

## This branch: three more items, stacked on the packed fonts

### 1. No strtod in the image (−4,992 bytes in every image)

`strtod` was used in exactly one place, `scpi_parse_number()`
([lib/scpi/scpi.c](/lib/scpi/scpi.c)), and it dragged newlib's `strtod` and
`__gethex` into every image: **4,210 bytes** for one call site.

It is replaced by a parser that keeps the digits as an exact integer and
applies the exponent through a table of exact powers of ten, so the value is
within an ULP or two of `strtod()`'s. `test_scpi` compares the two over a
set of arguments and over 2,000 random ones, and checks that both accept
and reject the same strings. INF and NAN are kept.

### 2. The plot's axis label needs no logarithm (−1,108 bytes)

`snprint_f()` asked libm for `log10f(span)` to decide how many decimals the
axis label gets — a label. The span's decimal exponent is found by scaling
instead, so libm's logarithm family (`__ieee754_logf`, `__ieee754_log10f` and
their wrappers) stays out of the image.

### 3. The render buffer only where a panel is driven (−19,200 bytes of RAM)

The 480 × 20 × 2 buffer the app draws into is the **metre's own**
([lib/hal/hal.c](/lib/hal/hal.c)), not the simulator's: the simulator's copy
is not in the device build at all. But every image carried it, including the
pin-free and console-only ones that never draw, and the chip has 48 KB of
SRAM. It is now allocated only when `HAL_LCD_ENABLED`.

| image | flash | saved | RAM (bss) | saved |
|---|---|---|---|---|
| `xdm1241` (pin-free) | 130,900 → 125,908 | −4,992 | 32,044 → 12,844 | **−19,200** |
| `xdm1241-serial` | 132,940 → 127,948 | −4,992 | 34,116 → 14,916 | **−19,200** |
| `xdm1241-panel` | 151,592 → 146,612 | −4,980 | 34,128 | — |
| `xdm1241-ui` | 150,652 → 144,640 | −6,012 | 35,216 | — |

## The packed fonts (Bob's `submit/space-d`, verified here)

Both fonts, not just the labels:

| font | before | packed | method |
|---|---|---|---|
| stock reading font (font 4) | 15,456 | **3,066** | column-major bitstream as run lengths, one byte a run |
| label fonts (4 sizes) | 31,586 | **19,192** | each row XORed onto the row above, 4-bit codes (`0 n` for n+1 zeros, 1–15 literal) |

Unpacked row by row as it is drawn; rows above the band are unpacked, not
drawn. 394 bytes of unpacker, no static RAM, 536 bytes more stack on the
deepest draw path.

**Verified here, independently of the author:** 524 host tests pass; **all 67
simulator screens** and **all 24 UI renders** are byte-identical to
`upstream/main`.

## What is left, and why it stays

| what | bytes | why it stays |
|---|---|---|
| `dtoa` and the `%f` path | ~5,300 | 52 call sites format readings with `%f`. A purpose-built formatter would remove newlib's, but it is a new piece of code to maintain and every reading would have to move to it at once (the linker keeps `dtoa` if any `%f` remains). |
| libm's `log`/`log10` | ~1,500 | the dB reading. `test_meas` holds it to **1e-9 dB** of `log10()`, and a polynomial over 16 decades cannot reach that in less code than libm's. |
| libm's `exp` | ~900 | the type-K thermocouple polynomial. |
| the soft-float double helpers | ~2,800 | the FPU is single-precision only (FPv4-SP-D16) and the measurement maths is double: the calibration factors need it. |
| the label fonts' glyph tables | 3,960 | the packed fonts' own tables; the author's design. |

## Negative results (recorded so they are not retried)

- **Glyph subsetting is dead**: only 4 of 98 glyphs are unused.
- **Removing float printf** (`-Wl,-u,_printf_float`): appears to save 4,760
  bytes — **but it is broken**. `lib_a-nano-svfprintf.o` carries a weak
  undefined `w _printf_float`, so it resolves to address 0 and `%f` would call
  address 0 on the meter. `%f` is used in 52 places, including
  `readout_value_ex()`. **Do not take this win.**
- **All `-Os`** saves 8,592 bytes but makes the screens take **68–84 % more
  cycles** (measure screen 57 → 96 ms, trend graph 101 → 186 ms). The
  compromise — `-Os` for the image, `-O2` for `lib/ui`, `lib/display` and
  `app_render` — keeps the drawing unchanged for 8,760 bytes, and is on the
  `feature/opt-f-os-hot-o2` branch, not here.
- **Menu/modal code is not the main offender**: `draw_screen` 4,752,
  `menu_value` 1,712, `menu_adjust` 1,544, `screen_plot_ex` 812,
  `screen_measure` 556, `screen_menu_ex` 484, `draw_buzz_modal` 372,
  `buzz_modal_apply` 160, `buzz_modal_key` 156, `buzz_modal_index` 106.
  Reusable menu code would help, but not by tens of kilobytes.
- **A "More"/second-row button costs no settings bytes** if it is a view over
  existing settings, but it does cost flash (new screen state, draw path, key
  handler) and 92 px of the 480 px rail width (`RAIL_W 92`), or a modal over
  the reading area (the existing modal is 210 px at x=176).
- **The QR code library is not in the image** (the LDF drops it), so there is
  nothing to gain there.

## Also blocked by the same budget

- **A second settings record** for per-screen thresholds and future settings.
  The current settings page is 4 KB (`0x0803B800`–`0x0803C7FF`);
  `0x0803C800`–`0x0803CFFF` (saved readings) and `0x0803D000`–`0x0803D7FF`
  (OWON state) are the remaining candidates below the untouchable stock area.
  Feasibility and a compressed encoding for thresholds are open questions in
  `0038a` §6b.
