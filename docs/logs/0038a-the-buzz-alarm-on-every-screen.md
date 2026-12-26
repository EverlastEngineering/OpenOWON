# 0038a — The Buzz alarm on every screen: the revised plan

**Date:** 2026-12-23 (revised 2026-12-23, same day)
**Feature:** B64, Buzz (the threshold alarm)
**Fixes:** the defect in [docs/current-defects/0003](../current-defects/0003-f5-is-blank-on-the-other-screens.md)
**Refines:** [0012](0012-the-alarm-is-plain-dc-volts-only.md), [0016](0016-the-buzz-submenu-replaces-the-column.md), [0024](0024-the-alarm-band-can-always-be-crossed.md), [0037](0037-one-step-ladder-and-the-range-key-is-ok.md)
**Folds in:** [0039](0039-a-threshold-of-zero-turns-the-alarm-off.md) and [0040](0040-the-millivolt-threshold-has-no-decimal-point.md)
**Supersedes:** 0038 (the first draft of this plan), for the points marked below

**This is a plan, not a change.** The owner's defect file says: "We need
to formulate a plan to allow it to be more agnostic so it will easily
work on all screens." The code is not touched until the plan is agreed.

This revision answers the review of the first draft (0038) and a second
review of the first revision. Where 0038 was wrong or self-contradictory,
this document says so and gives the corrected rule. The corrections are
marked **[fix]**.

---

## The problem

With **Buzz** as the F5 shortcut, the fifth button is blank on every
screen except DC volts, because the alarm was built as DC-volts-only:
the threshold is in millivolts, the ladder is the volt decade, and
three places in the code say `a->fn == MEAS_DCV`.

The owner wants the alarm to work on the other screens, and wants the
code **agnostic**: a table of the steps, the unit and whatever else each
screen needs, and one implementation that looks up the specifics.

The screens and what each needs:

| screen | the reading's unit | the alarm's base unit |
| --- | --- | --- |
| DC volts | volts | millivolts |
| AC volts | volts | millivolts |
| DC current | amps | microamps |
| AC current | amps | microamps |
| ohms | ohms | ohms |
| capacitance | farads | nanofarads |
| frequency (rate) | hertz | hertz |
| frequency (period) | seconds | microseconds |
| temperature | °C | tenths of a degree |

**[fix]** 0038 listed eight functions. There are **nine** screens: the
frequency screen shows the rate or the period, and the owner's answer
("in period mode the threshold is in seconds") makes those two
different things to set. §4 says why they are two slots and not one.

Continuity, diode and 4-wire ohms have no alarm of their own: continuity
is a beep at a fixed level and diode is a voltage with no threshold to
set.

---

## The plan

### 1. The threshold is per screen, in that screen's own base unit

The threshold stops being "millivolts" and becomes **a count in the
screen's base unit**. The base unit is in the code, not in the record.

| screen | the base unit | counts per SI unit (the scale) | the ceiling (the largest threshold) | where the ceiling comes from |
| --- | --- | --- | --- | --- |
| DC volts | millivolts | 1000 | 1 000 000 (1000 V) | the top DCV range (`APP_BUZZ_TH_MAX_MV` today) |
| AC volts | millivolts | 1000 | 750 000 (750 V) | the top ACV range (750 V; 787.5 V is the overload limit) |
| DC current | microamps | 1 000 000 | 10 000 000 (10 A) | the top current range |
| AC current | microamps | 1 000 000 | 10 000 000 (10 A) | the top current range |
| ohms | ohms | 1 | 50 000 000 (50 MΩ) | the top ohms range (55 MΩ is the overload limit) |
| capacitance | nanofarads | 1 000 000 000 | 50 000 000 (50 mF) | the top capacitance range |
| frequency, rate | hertz | 1 | 10 000 000 (10 MHz) | the counter reads 10 Hz–10 MHz (24 MHz does not read) |
| frequency, period | microseconds | 1 000 000 | 100 000 000 (100 s) | ten times the slowest reading (100 ms at 10 Hz) |
| temperature | tenths of a degree | 10 | 13 700 (1370 °C) | the type K table spans −270 … 1370 °C |

Every one of them is a **uint32** with room to spare. The scale column
is what the alarm multiplies the reading by (§4); it is not stored, it
is in the code.

**The ceiling and the ladder are two different things.** The ceiling is
the largest threshold a screen can hold — the meter's own top range.
The ladder (§2) is the **increment** ladder: its top entry is the
coarsest step the UP and DOWN keys take. So each ladder's coarsest
increment is at most one decade below its ceiling, and the ceiling is
reached in one step from it — 900 V + 100 V = 1000 V on DC volts, 40 MΩ
+ 10 MΩ = 50 MΩ on ohms, 9 MHz + 1 MHz = 10 MHz on frequency. This is
not a gap; it is how the meter already behaves, since today's DC-volts
ladder tops out at 100 V while the threshold may reach 1000 V.

**[fix]** 0038's ceiling table gave capacitance as "50 000 000
nanofarads (50 mF)" — correct — while its ladder stopped at 100 µF, so
the two halves of the plan disagreed. The ladder above now reaches
10 mF (§2), and the ceiling is stated as the meter's top range, which
is the same rule the other screens follow. 0038 also said frequency
reached 1 MHz; the counter reads **10 MHz** (24 MHz does not read,
docs/test-plan.md), so the frequency ceiling is 10 000 000 Hz. And
0038's temperature ceiling of 1000 °C is below the type K table's
1370 °C, so the ceiling is 13 700 tenths.

### 2. The ladder is one table of decades, each screen using a prefix of it

Every screen's increment is a **decade of its own base unit**. So the
ladder is one table of powers of ten, and each screen says how many of
them it uses:

| index | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| the increment | ×1 | ×10 | ×100 | ×1000 | ×10000 | ×100000 | ×1000000 | ×10000000 |

The increment for a screen at step index `k` is `10^k` counts of that
screen's base unit. The steps per screen:

| screen | base unit | steps (the indices it uses) | the finest increment | the coarsest increment |
| --- | --- | --- | --- | --- |
| DC volts | mV | 0..5 | 1 mV | 100 V |
| AC volts | mV | 0..5 | 1 mV | 100 V |
| DC current | µA | 0..6 | 1 µA | 1 A |
| AC current | µA | 0..6 | 1 µA | 1 A |
| ohms | Ω | 0..7 | 1 Ω | 10 MΩ |
| capacitance | nF | 0..7 | 1 nF | 10 mF |
| frequency, rate | Hz | 0..6 | 1 Hz | 1 MHz |
| frequency, period | µs | 0..7 | 1 µs | 10 s |
| temperature | 0.1 °C | 0..4 | 0.1 °C | 1000 °C |

Each ladder's coarsest increment is **at most one decade below its
screen's ceiling** (§1), so the ceiling is reached in one step from it
— 900 V + 100 V = 1000 V, 40 MΩ + 10 MΩ = 50 MΩ, 9 MHz + 1 MHz =
10 MHz — and no screen can be pushed past what the meter can read.

**[fix]** 0038 claimed "one table of six exponents" and that every
screen uses all six. That cannot be true: six decades of microamps
reach 0.1 A, not 10 A, and six decades of hertz reach 100 kHz, not
10 MHz. The table is still **one** table — of eight decades — and each
screen takes a prefix of it. That is the owner's "a table of the steps
range, the unit, and anything else we need, to reuse the code across
all the screens", with the per-screen part reduced to two numbers: the
scale and the step count.

**[fix]** a later draft of this document put the current ladder at
0..7 (1 µA … 10 A) and the rate ladder at 0..7 (1 Hz … 10 MHz),
which contradicted §1's ceilings: an increment of 10 A cannot exist on
a ladder whose top decade *is* the ceiling. The current ladder is now
0..6 (1 µA … 1 A) and the rate ladder 0..6 (1 Hz … 1 MHz), each with
its coarsest increment a decade below its ceiling.

The DC-volts ladder is unchanged: indices 0..5 are 1 mV .. 100 V, the
same six values as today (`app_buzz_step_mv[]`).

### 3. The threshold's text and the step's text use one formatter

The threshold must read "12mV" in DC volts and "4.7kOhm" in ohms. The
formatting rules are shared with the reading's own formatter
(`readout.c`), not copied:

- the SI prefix comes from `readout.c`'s `prefix()` table (`n`, `u`,
  `m`, `k`, `M`), so the threshold and the big digits cannot disagree
  about what "4.7k" means;
- the unit symbol comes from a per-screen table. It is written in
  **ASCII**, the way the measurement layer spells units ("kOhm",
  "uF", "mV", "Hz"), and the screen does the symbol swap itself:
  `disp_cp()` in `lib/ui/ui.c` turns "Ohm" into Ω and a "u" prefix into
  µ, so "4.7kOhm" is drawn "4.7kΩ" and "5.0uF" is drawn "5.0µF" with
  no code of ours involved;
- temperature is the one that needs the degree sign: the reading shows
  "°C" (the app's own unit string, `"\xC2\xB0" "C"`), so the
  threshold shows "100.0°C" and not "100.0C". The small, large and
  label fonts all carry "°";
- the decimals follow the count exactly, in the prefix the count lands
  in, with the trailing zeros trimmed — **except** that a value which
  is a whole number of prefix units shows one decimal when the prefix
  is not the base unit, and none when it is.

That rule reproduces today's behaviour exactly on DC volts and
generalises it:

| count | the text | why |
| --- | --- | --- |
| 12 mV | `12mV` | the prefix is the base unit: a tenth of a mV cannot be set (0040) |
| 90 mV | `90mV` | the prefix is the base unit |
| 5000 mV | `5.0V` | the prefix is not the base unit: one decimal is shown (0026) |
| 1090 mV | `1.09V` | the count is not a whole number of volts |
| 5000 µA | `5.0mA` | the same rule, in amps |
| 4700 Ω | `4.7kOhm` | the same rule, in ohms (drawn "4.7kΩ") |
| 1000 Hz | `1.0kHz` | the same rule, in hertz |
| 1000 (tenths) | `100.0°C` | the same rule, in tenths of a degree |

There is no "1000 mV against 1.000 V" ambiguity: the formatter works
from the **count**, not from a range, so it picks the prefix the count
lands in and never invents a second reading of the same number.

**The same formatter writes the step's text**, because the step is just
a count: 1 mV, 10 mV, 100 mV, 1V, 10V, 100V for DC volts; 1µA ..
1A for current; 1nF .. 10mF for capacitance. One function, two
callers.

**[fix]** 0038 said the threshold's text would call `readout_value_ex()`
and `readout_unit()` as they stand. It cannot: `readout_value_ex()`
takes the decimals **and** the unit exponent from the *range*
([readout.c:130](../../lib/app/readout.c), [readout.c:134](../../lib/app/readout.c)),
and the threshold is not on a range; passing a synthetic range would
give "1000 mV" instead of "1.000 V". `readout_unit()` adds " DC" and
spells ohms "Ohm" where the screen wants Ω. So `readout.c` gains two
small exported helpers (the prefix table, and a unit symbol without the
DC/AC qualifier), and the threshold's own formatter lives with them —
one set of unit rules, still.

### 4. The alarm is evaluated in the screen's own unit

`buzz_over()` compares the reading with the threshold. Today it divides
the threshold by 1000 to get volts. It becomes:

- the reading, in the screen's base unit: `round(displayed_value × scale)`;
- against the stored count.

One comparison, one multiply, no unit table at the call site.

**[fix]** 0038 said "one comparison, no unit conversion at all, because
both sides are in the same unit". That is only true if the reading is
already in the base unit, and it is not: `a->value` is SI (volts, amps,
ohms, farads, hertz, °C). The scale column in §1 is what closes the
gap; 0038 did not have it.

The reading that is compared is the same one the digits show, REL
included (`displayed()`), but **not** the dB or dBm figure: the alarm
compares the linear value, as it does today, so a dBm reading does not
change the threshold's meaning.

**The comparison is on counts, so it rounds.** The reading is a double;
the count is an integer. The alarm compares `round(reading × scale)`
with the stored count, which means the boundary is the count, not the
exact reading: a reading 0.4 of a count below the threshold still
alarms. That is the price of a threshold in a discrete unit, and it is
one count wide — 1 mV on DC volts, 1 µA on current, 1 nF on
capacitance. The band below hides it.

An overloaded reading has no value, so it does not alarm and clears
the latch.

#### Frequency in period mode (answered 2026-12-23)

The frequency screen can show the period instead of the rate, and the
owner has decided that **the threshold follows the screen**: in period
mode the threshold is in seconds.

Two facts from the code shape that decision:

- **period mode is one global toggle, not a range.** `a->period` is
  flipped by the FREQ key while the frequency screen is up
  (`app.c:650`) and stays set across a function change; the
  frequency function's "ranges" are unit codes chosen by magnitude
  (`meas_freq_code()`), not a ladder the user steps;
- **the dual display's frequency is always in hertz** — the secondary
  reading calls `readout_unit(fn, r2, false)`, so the period toggle
  does not reach it. The alarm is silent in dual display anyway.

So the period screen needs a threshold **of its own**: a count in
microseconds of period, with its own step ladder (§2) and its own
armed state. Storing one hertz count and showing its reciprocal would
be a lie — 1/th of an arbitrary count is not a count of anything, and
the reciprocal ladder would not be the reciprocal of the rate ladder
index for index.

The two slots are separate thresholds, not one threshold in two units:

- the rate screen's threshold is in hertz and is compared against the
  rate reading;
- the period screen's threshold is in microseconds of period and is
  compared against the period reading;
- the **armed** state is per slot too, so arming the alarm on the rate
  screen does not arm it on the period screen.

**The direction of the alarm follows the number on screen**, per
decision [0007](0007-the-alarm-follows-the-value-on-screen.md). On the
rate screen the alarm sounds when the rate is **over** the threshold. On
the period screen the reading is the period, so the alarm sounds when
the period is **over** the threshold — that is, when the rate is
**under** it. The same physical limit, read the other way round, and
the plan says so plainly because it is the one place where the alarm
does not mean "too high".

**The UP and DOWN keys swap on the period screen**, because the number
on screen is the reciprocal of the stored one: UP raises the number
the user sees, which lowers the rate.

A threshold of zero is still no threshold (0039), and it disarms that
slot in either mode.

### 5. The F5 button and the alarm's gating

Three places say `a->fn == MEAS_DCV`:

- **the button's label** (`app_build_view()`): it shows the threshold
  with its sign. It becomes the threshold of **the screen on show**,
  in that screen's unit.
- **the shortcut** (`f5_shortcut()`): it opens the submenu. It opens it
  on every screen except the three with no alarm.
- **the alarm** (`app_beeping()`): it is evaluated on every screen
  except the three.

The dual display and power mode keep the alarm silent, as they do now.

### 6. The storage

The record grows. The store's record size does not change: the record
carries a CRC over its payload and a length, so a record written at a
different layout would either fail validation or be read under the
wrong rules. The layout below is **105 bytes**, inside the 112-byte
payload the settings store has room for (`SETTINGS_MAX_LEN` is 112,
`STORE_MAX_PAYLOAD` is 112).

Bytes 0..55 are unchanged. From byte 56:

| byte | what |
| --- | --- |
| 56..59 | DC volts threshold, mV (u32 LE) |
| 60..63 | AC volts threshold, mV |
| 64..67 | DC current threshold, µA |
| 68..71 | AC current threshold, µA |
| 72..75 | ohms threshold, Ω |
| 76..79 | capacitance threshold, nF |
| 80..83 | frequency threshold (rate), Hz |
| 84..87 | frequency threshold (period), µs |
| 88..91 | temperature threshold, tenths of a degree |
| 92..100 | the step index per slot: DC V, AC V, DC I, AC I, Ω, cap, freq rate, freq period, temp (u8 each) |
| 101..102 | the armed bits, one per slot (bit 0 = DC volts; nine bits used) |
| 103 | the sign bits: DC volts, DC current, temperature (one bit each) |
| 104 | the armed state survives a power cycle (0 = off, 1 = on) |

The **sign** bit exists only for the bipolar screens — DC volts, DC
current and temperature can read negative; AC volts and AC current are
RMS and always positive, and so are ohms, capacitance and frequency.

**[fix]** 0038's arithmetic (65 − 9 + 32 + 8 = 96) only closed if the
sign, the power-up row and the armed flag were deleted. They cannot
be: `buzz_armed` is the alarm's state, `buzz_powerup` is the "recall
the armed state" row, `buzz_either_sign` is a menu row and a SCPI
setting. They are kept — as **bits** (§"Left to the owner", question 4
below) — which is why the record is 105 bytes and not 96.

### 6a. The record is nearly full — for the upstream code owner

**The settings record reaches 105 of its 112 payload bytes with this
change. Only 7 bytes are left.**

That is the cost of the owner's own decisions: nine separate
thresholds, nine separate step indices, and per-slot armed and sign
bits, all inside a record that was already carrying every preference
the meter has. The alternatives were worse — sharing the DC and AC
thresholds would have saved four bytes and lost the ability to set a
different limit for AC and DC, which the owner explicitly wants;
dropping the sign and power-up rows to reach 0038's 96 bytes would
have deleted live settings; and putting the period threshold in the
rate slot would have made the period screen's threshold a lie.

**What this means for whoever picks this up next:**

- **The record is a scarce resource now.** The next setting that wants
  a byte will not find one. Before adding a field, something has to
  come out, or the store's record size has to grow — and growing it
  is *not* free: `STORE_RECORD_SIZE` cannot change without stranding
  every meter's existing settings, because the record carries a CRC
  over its payload and a length, and a record written at a different
  size will not validate against a different layout. That is the
  constraint that keeps this at 105 bytes rather than 200.
- **The way out is a second record, not a bigger one.** The settings
  store already supports a second size (`store_open_sized()` takes 128,
  256 or 512 bytes), and the calibration record uses 512
  (`UCAL_REC_SIZE`). If the preferences really do outgrow 112 bytes,
  the honest fix is a second settings record in its own store, with
  its own version — not a re-sized one.
- **The version is now the layout number**, so a second record is a
  second version, and the reader can tell them apart without a byte
  in the payload.
- **The per-slot bits are the cheap part.** Armed and sign are one bit
  each per slot, and the per-slot step index is one byte. If bytes
  ever run short, these are the parts to compress; the thresholds, at
  four bytes each, are the part that has to stay.
- **This is also why the period threshold has no room to be derived
  from the rate threshold** (§4): there is nowhere to put it.

**Nothing about this blocks the change.** It is a warning about what
comes after it, recorded here so it is not discovered the hard way by
the next person to want a byte.

### 6b. The space budget: flash, SRAM and the settings record

The owner asked whether the firmware is "overall limited in space and
RAM", and whether a second settings record is feasible. The answers,
measured on the current `xdm1241-ui` build:

| what | size | used | free |
| --- | --- | --- | --- |
| **the app image** (flash, 18 bootloader packs) | 184,320 bytes | 179,744 | **4,576 bytes** |
| **SRAM** (48 KB) | 49,152 bytes | ≈ 36 KB (data 652 + bss 35,640) | ≈ 13 KB, of which 1 KB heap + 1 KB stack are reserved |
| **the settings record** (one store slot's payload) | 112 bytes | 65 today, 105 with this change | **7** |
| **the settings store** (two flash pages) | 2 × 2,048 bytes | 16 slots of 128 bytes | plenty of slots |
| **the data log** | 23 pages, 10,668 readings | — | — |
| **user calibration** | two store pages, 512-byte records | — | — |
| **saved readings** | one page | — | — |

**The flash is the tight one, and it is tight now, before this
change.** 4,576 bytes free is about 4 % of the app region. The region
cannot grow: a 19th pack would end at 0x08030000, where our own data
log starts, and the installers refuse an image that reaches it
(`scripts/serial-update.py` checks against `OUR_LIMIT`). There is no
free flash anywhere else — every other region is spoken for:

```
0x08002800-0x0802F7FF  our app        18 packs, 4.5 KB free
0x08030000-0x0803A7FF  data log      23 pages, in use
0x0803A800-0x0803B7FF  user cal      2 pages, in use
0x0803B800-0x0803C7FF  our settings  2 pages, in use
0x0803C800-0x0803CFFF  saved list    1 page, in use
0x0803D000-0x0803D7FF  OWON's state  never ours
0x0803D800-0x0803FFFF  stock records never erased
```

So a new feature that needs code must pay for itself in flash. That is
the real constraint on this project, and it is worth stating plainly:
**the settings record is not the scarce resource — the app image is.**
Seven free bytes in a record is awkward; 4.5 KB of code is 4.5 KB of
code.

**A second settings record is feasible, and cheap.** The store already
supports it: `store_open_sized()` takes a record size of 128, 256 or
512 bytes (`STORE_RECORD_MAX`), and the user calibration already uses
a **512-byte** record in its own two pages (`lib/app/ucal.c`,
`UCAL_REC_SIZE`). So the shape for "more settings than fit in one
record" is already in the codebase:

- a **new pair of flash pages** for the new record, and
- a **new store** opened with `store_open_sized()`, and
- a **new version number**, so the two records are told apart the same
  way the settings record tells its own layouts apart (§7).

Where the pages come from is the whole question, and the answer is not
comfortable:

- the **data log** (23 pages, 10,668 readings) could give some back;
  it is the largest region and the least precious, but it is a
  recording feature people use;
- the **saved readings** page (169 readings) could go, but that is a
  feature too;
- the **app region** cannot give anything back — it is the code.

**So the honest answer is: a second settings record is easy to
implement and expensive to place.** The mechanics are free (the store
already does it); the flash is not. That is a decision for the owner,
and it is the reason this plan does not silently assume more room than
there is.

**What this plan costs.** 40 bytes of settings record (105 − 65) and a
few hundred bytes of code for the tables and the per-screen lookups.
The code is the bigger half of it — the per-screen tables, the
formatter and the migration are all code, and the app image has 4.5 KB
free. That fits, but it is not room to spare, and it is the reason the
plan's tables are static and the formatter is shared rather than
re-invented per screen.

### 6c. The F5 shortcut itself: a second row of keys (the owner's other idea)

The owner finds the single rotating F5 choice unusable: with Buzz chosen,
Speed is two menus away, and the rotation means the button's meaning is
whatever was last picked. They propose a **"More" button that opens a
second softkey row on another screen**, the way Rigol scopes do — a row of
four controls, with Back on F5 — so the fifth button stops being one
choice out of four and starts being a page.

**This is not a settings-record problem.** It costs **no settings bytes at
all** if the second row is a *view* over existing settings rather than new
settings: Speed, Beeper, Theme, Buzz are all already stored. It costs:

- **code**, and flash is the scarce resource (§6b): a second key row is a
  new screen state, a new draw path, a new key handler and a new place in
  the view struct. The modal machinery that already exists (a list beside
  the keys, `BUZZ_MODAL_*`) is the nearest thing to it, so this is not
  from scratch — but it is not free either, and it competes with the
  per-screen Buzz work for the same 4.5 KB.
- **screen real estate**: the rail is 92 px wide and 320 px tall
  (`lib/ui/ui.h`), with five key slots at ~64 px each. A second row of four
  keys needs either a second rail column (92 px of the 480 px screen, or
  19 % of the width) or a modal over the reading area — the existing modal
  is 210 px wide at x = 176, which is exactly the space a row of four
  short keys would want.
- **one settings byte, maybe**: if the second row is a *page* the user can
  page through, the page index may want remembering. That is 1 byte, and
  there are 7. But it can be **not stored** — the page can reset to the
  first on every boot, which is what most scopes do.

**The interaction with Buzz.** This is the important part. A "More" row
solves the owner's complaint about the rotation *and* gives the per-screen
Buzz submenu a natural home: the Buzz settings could live on the second
row rather than in a modal that takes over the whole column (decision
0016). So the two ideas are not competing — **the More row is the natural
home for the per-screen Buzz controls**, and building it first may make
the Buzz work smaller, not bigger.

**The recommendation, for the record:** the More row is the better
paradigm and is worth doing, but it should be **designed and built
separately** from the per-screen Buzz work. Folding a UI redesign into a
settings change would make both harder to review and would spend the
flash twice over. The per-screen Buzz work can ship first on the current
single-row F5, because the *alarm* itself (the part that matters) needs no
new UI at all — only the submenu's contents change.

**One honest note on the deferral.** The owner wants to defer decision A
(the period screen's alarm direction) and says "if we can't fix B we can't
go ahead with this in all screens anyway". The two are unrelated: A is the
direction of the alarm on one screen, B is the space. Nothing about B
blocks A, and nothing about A is blocked by B. But deferring A does block
writing the period screen's code, and it does block the last of §3's
"surfaces" work, so the honest sequence is: **fix B (the space) first, then
A, then the code.**

### 7. The migration: the record's own version, not its length

**[fix]** an earlier draft of this document used the record's **length**
(65 old, 100 new) to tell the layouts apart, and also put a marker
byte at the end. Two discriminators for one job, and the length one
weak: a future layout that happens to be the same length would be read
under the wrong rules.

The store already carries a version for exactly this. Each store
record has a **version** field beside its length
(`lib/store/store.c`: `+8 len (u16), version (u16)`), and
`settings_apply()` is already handed it. The settings record's
version is `SETTINGS_VERSION`, and it is written with the record
(`store_save(..., SETTINGS_VERSION)`).

So:

- **`SETTINGS_VERSION` becomes 2.** A new record is version 2.
- **`settings_apply()` accepts version 1 and version 2** and rejects
  anything else, as it rejects anything else today. Version 1 is the
  old 65-byte layout; version 2 is the new one.
- **no marker byte.** The version is the discriminator; the payload
  keeps the 105 bytes of settings and nothing else.
- a future layout is version 3, and version 2's reader rejects it —
  the same way it rejects an unknown version today, by keeping the
  defaults. Nothing has to guess.

**[fix]** an earlier draft said "the settings version does not change,
because `settings_apply()` throws a record away whose version it does
not recognise". That was true of the *old* reader, which accepted
exactly one version. The fix is to make the reader accept two, not to
freeze the version: the version is the right place for the layout
number, and using it keeps a byte free for a settings field.

**One trap for whoever writes the code.** `settings_apply()`'s version
argument is `SETTINGS_VERSION` in most of the tests
(`test/test_app/test_app.c` passes it in some forty places). Once the
constant is 2, those calls describe a **version 2** record — so the
tests that feed an *old* record must pass **1** explicitly, or they
will silently exercise the new layout against old bytes. The migration
tests are the ones that matter here.

On load, an old record's DC-volts threshold becomes the new DC-volts
threshold (both are millivolts, so the number is unchanged), the old
step index becomes the DC-volts step index (the old ladder was
1 mV .. 100 V, which is exactly indices 0..5 of the new one), and the
old sign, power-up and armed bytes become the DC-volts bits. The other
eight slots get their defaults.

Inside an old record, the old byte-64 marker still does its old job: a
record with 0 or 1 there was written before the one ladder, so its step
index is moved as decision 0037 says. That check happens only on the
version-1 path — on a version-2 record, byte 64 is half the AC-volts
threshold and is never read as a marker.

---

## What is decided here, and what is left

**Decided:** the threshold is per screen, in that screen's base unit,
as a uint32; the ladder is one table of eight decades, each screen
using a prefix of it; the threshold's and the step's text come from one
formatter over `readout.c`'s prefix table; the alarm compares the
reading, multiplied by the screen's scale and rounded, against the
stored count; a zero threshold is no threshold (0039) and disarms that
slot; the record grows to 105 bytes of 112; the store's record size
does not change; and the settings **version** becomes 2, with the
reader accepting version 1 and migrating it.

**Left to the owner:**

1. **The default threshold per screen.** A zero default is **not**
   wrong — it is inert. 0038 said "a threshold of zero means 'always
   beep'", and that is wrong: decision 0039 made zero mean "no
   threshold", which disarms the alarm (it does not beep). The default
   is still worth having, so the F5 button and the submenu show a
   number before the user has set one. **Answered 2026-12-23: the
   proposed defaults below are accepted.**
2. **Whether the alarm on AC volts and AC current should use the same
   threshold as DC.** **Answered 2026-12-23: they get their own.** The
   cost is four bytes in a record that is nearly full — see the
   warning in §6a.
3. **Whether the frequency screen gets an alarm at all.** **Answered
   2026-12-23: yes, and in period mode the threshold is in seconds.**
   The rule is in §4.
4. **Whether the armed state and the sign are per screen or global.**
   **Answered 2026-12-23: per screen** (bits 101 and 103), because a
   global armed flag would arm screens whose thresholds the user never
   set. The sign only means anything on the bipolar screens.
5. **How far the change goes beyond the app code.** **Answered
   2026-12-23: all of it** — the app code, the SCPI commands, the Link
   page, the Utility menu row and the documentation all become per
   screen (the table below).

### The default thresholds, answered 2026-12-23

| screen | the default threshold | as it reads |
| --- | --- | --- |
| DC volts | 5000 mV | 5.0V |
| AC volts | 5000 mV | 5.0V |
| DC current | 5000 µA | 5.0mA |
| AC current | 5000 µA | 5.0mA |
| ohms | 500 Ω | 500Ohm |
| capacitance | 5000 nF | 5.0uF |
| frequency, rate | 1000 Hz | 1.0kHz |
| frequency, period | 100 000 µs | 100.0ms |
| temperature | 1000 (tenths) | 100.0°C |

---

## The surfaces this change touches

Not only the app. Each of these assumes one DC-volts threshold today
and has to become per screen (answered: all of them):

| surface | today | the change |
| --- | --- | --- |
| `SYST:SETT buzz_threshold` | millivolts, DCV | one name per screen, in that screen's base unit |
| `SYST:SETT buzz_step` | six options, DCV | one name per screen, with that screen's own decades |
| `VOLTage:BUZZ:THREshold` | volts, DCV | DC volts, unchanged, or per screen |
| `VOLTage:BUZZ:STATe` | the armed state | per screen |
| the Utility menu row `MI_BUZZ_TH` | the threshold | the threshold of the screen on show |
| the Link page's "Buzz threshold (0.1 V)" | one field | one field per screen |
| `docs/settings-storage.md` | the record layout | the new 105-byte layout, version 2 |
| `docs/features.md`, `docs/comparison.md`, `docs/scpi.md` | Buzz is DCV-only | per screen |

### The SCPI names, and why they cannot collide

`setreg_find()` compares the name with `strcmp` against a table of
settings — **exact match, no prefixes, no aliases**
(`lib/app/setreg.c`). So a new name can never shadow an old one, and
`buzz_threshold` and `buzz_threshold_acv` are two different settings,
not two readings of one.

The names are **lower case**, because the SCPI parser upper-cases the
*command* path and leaves the *arguments* as they were typed
(`lib/scpi/scpi.c`), and the settings table is lower case today. A
script that says `SYST:SETT buzz_threshold` keeps working and keeps
meaning DC volts.

So the new names are the old one plus a suffix for the screen:

| name | screen |
| --- | --- |
| `buzz_threshold` | DC volts (millivolts) — the old name, unchanged |
| `buzz_threshold_acv`, `_dci`, `_aci`, `_ohm`, `_cap`, `_freq`, `_freq_period`, `_temp` | the other screens |
| `buzz_step`, `buzz_step_acv`, … | the same, for the increment |
| `buzz_sign`, `buzz_sign_dcv`, `buzz_sign_dci`, `buzz_sign_temp` | the bipolar screens only |

`SYST:SETT:LIST?` answers every setting by name, so the new names
appear there; the Link page reads that list, and its label table
(`esp32/web/js/app.js`) needs an entry for each new name, or the page
shows the raw name.

---

## Consequences if it is done

- `app_buzz_step_mv[]` and `app_buzz_step_text[]` (the DC-volts ladder)
  are replaced by one table of decades and a per-screen table of
  scale, step count and unit symbol.
- `buzz_th_mv` becomes `buzz_th[9]`, one count per screen.
- `buzz_step` becomes `buzz_step[9]`, one exponent per screen.
- `buzz_armed` and `buzz_either_sign` become bit masks.
- `buzz_thresh_text()` becomes one formatter for the threshold and the
  step, over `readout.c`'s prefix table.
- `buzz_over()` compares two numbers in the same unit.
- The F5 button, the shortcut and the alarm's gating all read one table
  of "which screens have an alarm".
- The settings record grows from 65 to 105 bytes; the store's record
  size does not change, and the settings version goes from 1 to 2 with
  the reader accepting both.
- The bench card needs a new section: the alarm on each screen, with a
  reference part for each.
