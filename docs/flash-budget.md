# The image's size: what is used, what is free, and what to do about it

The meter's application region is **184,320 bytes** — 18 of OWON's 10,240-byte
bootloader packs, `0x08002800`–`0x0802F7FF` (`linker/app.ld`). A 19th pack
would reach the data log at `0x08030000`, so the region is a hard limit. The
stock records at `0x0803D800`+ are never erased, so they are not candidates
either.

`make size` measures the `xdm1241-ui` image and prints what is used, what is
free, and where the bytes went. `make flash-budget` fails if the image grew
past the cap in `scripts/flash-size.py` - and the cap is the region's own
size, the hard limit - so the linker is what really holds the line. Growth is
visible rather than silent: the free bytes are printed, and the history is
the table below.

## Where we are

| build | text+data | free in the region |
| --- | --- | --- |
| `main` (0.2.5, 4 bpp label fonts) | 175,108 | 9,212 |
| `main` today (2 bpp label fonts, PR #56) | 128,304 | 56,016 |
| `feature/ui-panel-changes-only` (the panel framework) | 130,904 | 53,416 |
| `feature/experimental-table-system` (the settings table, and F5 = More) | 130,224 | 54,096 |
| `feature/experimental-table-system` (and our own decimal printing) | 125,824 | 58,496 |
| `feature/experimental-table-system` (and no libm `log10`) | 124,768 | 59,552 |
| `feature/experimental-table-system` (and no libm at all) | 123,336 | 60,984 |
| `feature/experimental-table-system` (and the review's fixes) | 123,272 | 61,048 |
| `main` at 0.2.6-rc1 (#76 with #81, #82, #83, #84) | 123,588 | 60,732 |
| `feature/experimental-table-system` (and the panel's keys: the Range key, the modal's owner, the dBm reference's box) | 123,476 | 60,844 |
| `feature/experimental-table-system` (merged with `main` at 0.2.6-rc1, the modal window and the warning sweep) | 123,812 | 60,508 |
| `main` at 0.2.6-rc2 (#85, #95, #96, #98, #100, #101) | 124,332 | 59,988 |
| `feature/alarm` (the threshold alarm on the panel framework, on PR #87's settings headroom) | 128,560 | 55,760 |
| `feature/alarm` (feedback: Options, button values, Options rail counts, ON/OFF alarm rail row, signed ALARM link, top-bar A, Utility power-up, rail compaction) | 129,656 | 54,664 |
| `feature/alarm` (merged with `main` 0.2.6-rc2; settings record map replaces the shelves, compact alarm fields) | 131,016 | 53,304 |
| `feature/boot-logo` (merged with `feature/alarm` and `main` 0.2.6-rc2; adds the boot logo) | **133,452** | **50,868** |

**The cap is now the region's maximum.** `scripts/flash-size.py` used to carry
the image's own size as its cap, so every change that grew the image had to
raise it. The cap is now the region's own size - **184,320 bytes** - so it
does not move as the work grows, and it cannot be raised past what the
linker allows. On `feature/boot-logo` (merged with `feature/alarm` and
`main` 0.2.6-rc2) the image is **133,452 bytes**; the region has **50,868
bytes** free for the work that is left. That is **9,120 bytes** over `main`
0.2.6-rc2 (**124,332**, 59,988 free): **6,684 bytes** for the threshold alarm
with the owner's feedback pass and the merge with `main` that brought the
settings record map in place of the shelves and the compact alarm fields,
plus **2,436 bytes** for the boot logo (the RLE logo asset, its drawing,
platform splash gating and tests) over `feature/alarm`'s **131,016** (53,304
free). The pre-map alarm branch was **129,656** on `main` 0.2.6-rc1 (5,844
over its 123,812).

**The old budget note was stale.** It was written before the label fonts went
to 2 bits per pixel, and it is the reason the panel framework looked
unaffordable. It is affordable: **56 KB free**, not 9 KB.

The panel framework costs **2,600 bytes** — 1,078 bytes of panel symbols and
the rest the wiring in `app.c` and the two page tables. That is the price of
the engine, paid once.

## Where the bytes are

From `make size` on `feature/ui-panel-changes-only` (130,904 bytes):

| area | bytes | what it is |
| --- | --- | --- |
| fonts | 22,742 | the reading font (RLE) and the four label fonts |
| libc / libgcc | 20,296 | the C library, the float maths, `printf` (13,576 now: no float printing) |
| app | 18,291 | `lib/app`: the pipeline, the keys, the views |
| other | 37,149 | the HAL, the acquisition, the store, the log |
| ui-draw | 7,012 | `lib/ui`: the screens and the fonts' drawing |
| measure | 5,086 | `lib/measure`: the arithmetic |
| menu | 3,228 | the Utility menu and the SCPI settings |
| hal | 12,922 | `lib/hal`: the GD32 |
| scpi | 1,488 | the SCPI parser |
| panel | 1,078 | the panel framework |

The biggest single symbols:

| bytes | symbol |
| --- | --- |
| 8,413 | `lf_unit_bits` (the unit font) |
| 6,234 | `app_build_view` (the screen's text) |
| 3,748 | `main` |
| 3,066 | `stock_font4_rle` (the reading font) |
| 3,015 | `lf_label_bits` |
| 3,004 | `_dtoa_r` (the C library's double-to-text) - gone, see `lib/fmt` |
| 2,837 | `lf_large_bits` |
| 2,640 | `sample` |
| 2,520 | `app_key` |

## The levers, and what each is worth

### The C library's float printing: 4,192 bytes, taken

`_dtoa_r` (3,004), the float `vfprintf` path and the weak `_printf_float`
(1,136) existed for the **28 call sites** that used `%f` or `%g`. The
readings are already known to a fixed number of decimals, so `lib/fmt`
prints them itself: the digits of a double are exact (it is a dyadic
rational, so its decimal expansion is generated digit by digit, with no
rounding until the last step) and the rounding is round half to even, which
is what newlib (the meter's C library) and the host's C library both do.

**Done:** `lib/fmt/fmt.c` prints fixed (`%f`), scientific (`%E`) and
general (`%g`) numbers; every call site in `lib/app` and `lib/ui` uses it,
and `-Wl,-u,_printf_float` is gone from the build. The image went from
**130,224 to 125,824 bytes**: **4,400 bytes saved**, not the 7,000 the first
estimate suggested (the float helpers and the shared `printf` machinery
stay: the integer conversions need them).

It has to be **byte-identical**, and it is: `test/test_fmt` formats
thousands of values with both the C library and `lib/fmt` and compares the
strings, including the awkward ones (rounding ties, `0.000109`, the extremes
of every range), and every simulator screen is byte for byte the same.

One place the host's libc is not the oracle: the `#` form of `%g`. When a
value rounds up across a power of ten - `99999.5` to five significant digits
is `100000` - the mantissa is `1` and nothing else, and the `#` flag asks for
the trailing zeros to be kept, so the answer is `1.0000e+05`. glibc drops
them and prints `1.e+05`; newlib, the meter's C library, keeps them, as the
C standard says. The test therefore checks that form against the standard,
worked out from the host's own `%e`, which every libc agrees on.

Two limits, both outside anything the meter prints: the fixed form of a
value of 1.7e38 or more is out of range (the integer part's digits do not
fit the arithmetic), and a value below 2e-22 is scaled into [1,10) in
floating point, which is right to about 13 places.

### The settings table's rows: 96 bytes, taken

Every setting is a row in `lib/app/uivalue.c`, and there are 41 of them in
the image, so **every byte of a row is 41 bytes of flash**. The row had
ten one-byte fields; six of them fit in a byte and a half between them, so
they are bit fields now and the row is four bytes shorter.

The same idea, once more, on the rows that print a number with a unit:
`UVF_PCT`, `UVF_MS`, `UVF_HZ` and `UVF_OHM` were four cases and four
format strings; they are one case now, and the suffix sits in the row's
own `tab` field ("%", " ms", " Hz", " Ω").

### The C library's maths: about 1,400 bytes, taken

The chip has no floating-point hardware, so every double operation is a
software one, and the C library's maths is large for it. `sqrt` and `exp`
between them were worth about 1.7 KB of the image, for four calls a second:
the AC RMS reading, the PT100's closed form, the thermocouple's ITS-90
term, and the standard deviation on the statistics screen.

`lib/math` has its own:

- `mat_sqrt` is the **correctly rounded** square root - the same answer the
  C library gives, bit for bit. Newton on the mantissa, and then the last
  step decided with the *exact* residual (`m - y*y`, computed with Dekker's
  split), because the step below a value and the step above it are not
  always the same: at a power of two the one below is half the one above.
  `test/test_math` compares it with the library's over 420,000 random bit
  patterns, the extremes, and the values the meter asks for.
- `mat_exp` reduces the argument with a two-part `ln2` and sums the
  series; its error is under 1e-15 over the range the thermocouple uses
  (the argument runs from 0 down to -163).
- `mat_fmax` and `mat_lround` are the two small ones the app used.

The image went from **124,768 to 123,272 bytes**, and **the image now has
no libm in it at all**.

### The same setting written out four times: about 2,970 bytes

`menu_value` (1,280), `menu_adjust` (1,288), `setreg_get` (266) and
`setreg_set` all switch over the same 42 settings. `setreg.c` already carries
a table of every setting with its range and step, and then ignores it.

Describing each setting **once**, in a table, and letting the Utility menu,
the per-function menus and SCPI all read it, turns a new setting from four
switch cases into one table row.

**Done, on `feature/experimental-table-system`:** `lib/app/uivalue.c` holds
the table; `menu.c` and `setreg.c` read it. The four switches and the two
parallel tables are gone.

The measured saving is **128 bytes** (130,904 → 130,776), not the 1,500 the
first estimate suggested. The reason is in the numbers:

| | bytes |
| --- | --- |
| `menu_value` + `menu_adjust` + `setreg_get` + `setreg_set` (the old switches) | ~3,300 |
| `defs[]` + `menu_labels[]` (the old tables) | ~1,160 |
| `uivalues[]` (the new table, 42 rows of 36 bytes) | 1,512 |
| the new engine (`uivalue_text_of`, `_adjust`, `_set`, `_options`) | ~1,200 |
| the hooks that moved out of the switches into their own functions | ~1,200 |

The old switches carried their own special cases; those became separate
functions, and they cost about what they cost before. The table is bigger
than the two tables it replaces, because it holds more per row (where the
value lives, how it prints, how a press changes it).

So this change buys **extensibility**, not flash: a new setting is one table
row of data and **no code at all**, where it used to be a case in four
switches.

The next stage, the panel's "row that names a setting", paid for itself:
the table's rows went from 36 bytes to 28 (the hooks became one switch
each rather than two function pointers), and F5 always being **More** took
the F5 shortcut and its setting out of the code. Together: **130,776 ->
130,224 bytes**, so the branch is now 680 bytes *smaller* than the panel
framework alone, and 8,080 bytes smaller than `main` before the fonts
changed.

(The cap in `scripts/flash-size.py` came down with the next saving, to
**123,272**: the image must not grow past what it is now. It is now the
region's maximum instead - **184,320 bytes** - so it does not have to be
raised again, and cannot be raised past what the linker allows.)

### The panel framework's hooks: the thing to fix before adding features

The panel framework's own note says a new menu is "about 35 bytes a row" —
but that is only true when the row is plain data. A row that is the meter's
own state (the input jack, the speed, the theme) becomes a **hook**: a case
in a switch, in three places.

The same alarm, built twice, shows the cost:

| the same alarm, built two ways | image size |
| --- | --- |
| written by hand (`feature/buzz-per-function-threshold`) | 134,924 |
| built on the panel framework (`feature/buzz-panel-framework`) | 137,668 |

**The framework version is 2,744 bytes bigger.** The hand-written version had
one modal and three helpers; the framework version spread the job across the
engine plus nine separate hook cases.

So the framework is not a saving on its own — it is a saving from the
*second* feature onwards. To make it pay from the first, rows must be able to
name a setting directly, so only the values that genuinely change the
hardware (the mA/A input) need a hook.

### `app_build_view`: 6,234 bytes, the biggest function

One straight line of text building for every screen. Making it table-driven is
a separate piece of work, with its own measurement. Not yet started.

### The fonts: 22,742 bytes

Already at 2 bits per pixel (PR #56, 15.7 KB smaller). The next step would be
packing them further (Bob's `submit/space-d`: run-length coded, the same
pixels), which is worth a few KB more.

## The rule

**The image must fit in the app region**, and the region does not grow: 18
packs, 184,320 bytes, `0x08002800`-`0x0802F7FF`. An image that outgrows it
fails to link (`linker/app.ld`), and the installers refuse a 19th pack, so
the limit is the meter's, not ours.

The cap in `scripts/flash-size.py` is that same number, so `make flash-budget`
(failing in CI) says so before the link does. It used to be the image's own
size, which meant every change that grew the image had to raise it, with a
reason in the message - a way of making growth visible. Now the free bytes
are printed by `make size`, and the table above is the history.

Growth is still worth watching, because the region is not endless: **50,868
bytes free** on `feature/boot-logo` today (59,988 on `main` 0.2.6-rc2). The levers below are what buys more. The panel
framework's own history is the example of a cost worth paying: **2,600
bytes**, and it was worth it only because it was going to carry a dozen
menus.

## The numbers on the other branches

| branch | image | what it shows |
| --- | --- | --- |
| `main` | 128,304 | today |
| `feature/ui-panel-changes-only` | 130,904 | the panel framework (+2,600) |
| `feature/experimental-table-system` | 130,224 | the settings table and F5 = More (-680 on top of that) |
| `feature/experimental-table-system` | 125,824 | and our own decimal printing (-4,400) |
| `feature/experimental-table-system` | 124,768 | and no libm `log10` (-1,056) |
| `feature/experimental-table-system` | 123,336 | and no libm at all (-1,432) |
| `feature/experimental-table-system` | 123,272 | and the review's fixes (-64) |
| `feature/experimental-table-system` | 123,476 | and the panel's keys: the Range key, the modal's owner, the dBm reference's box (+208) |
| `main` (0.2.6-rc1) | 123,588 | merged with #81 (capacitance counted quietly), #82 (5/50 mF on the 4.9152 MHz clock), #83 (bar in HOLD), #84 (HOLD in red) and the RC's version string: +316, the cap raised to it |
| `feature/experimental-table-system` | **123,812** | merged with `main` at 0.2.6-rc1 (#81-#84 and the RC's version string), the modal window (-4) and the warning sweep; the cap is the region's maximum now (184,320), not the image's size |
| `main` (0.2.6-rc2) | **124,332** | #85 merged (the row above), then #95 (SCPI long numbers), #96 (INTF on the interrupt line), #98 (record screen keeps its readings), #100 (5/50 mF bent charge), #101 (serial by DMA) and the version string: +520 |
| `feature/buzz-per-function-threshold` | 134,924 | the alarm, hand-written |
| `feature/buzz-panel-framework` | 137,668 | the same alarm on the framework |
| `main` without the float printing | 121,244 | the float-print win, measured |
