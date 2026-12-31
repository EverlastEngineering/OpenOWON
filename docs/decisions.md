# Decision record

Decisions worth keeping, with the reason. One entry each: what was decided,
why, and what it costs. The code is the truth; this is the why.

## 2026-12-30: the settings record map replaces the shelves; the alarm is its first consumer

**Decision.** `feature/alarm` takes `main`'s settings-record architecture:
the per-function shelf array (`app_t.pset`, `PANEL_NSLOT`) is removed and
shared settings live in an explicit, tool-managed map
(`lib/app/settings_record.map`, `scripts/record-map.py`), copied raw to and
from `app_t.extra`. The threshold alarm allocates its fields through the
tool: `alarm_th` (u16 x 9, byte-aligned at 56.0, three significant digits
plus decimal exponent in counts), `alarm_armed` (1 bit x 9 at 74.0),
`alarm_sign` (1 bit x 3 at 75.1) and `alarm_powerup` (1 bit at 75.4,
default 1). Alarm steps are RAM only. The record is 76 bytes (56 legacy
preferences + 20 alarm bytes), leaving 155 bytes free below the 231-byte
new-format ceiling. `settings.c` holds no alarm-specific code: the generic
map copy loads raw bytes and `alarm_validate()` runs at boot (restoring the
screen default and disarming on malformed or over-ceiling thresholds, and
disarming all when power-up is off). This supersedes the storage details of
the 2026-12-29 shelf and alarm entries above (`pset` shelves at 56..143 and
the 50-byte alarm block at 144..193), which describe layouts that never
shipped.

**Why.** The shelves reserved 176 bytes (88 after the earlier halving) for
no shipped user and could not express per-screen values (the alarm's nine
screens are not the eleven functions). Explicit allocation lets a boolean
cost a bit and a field exist only where needed; the compact alarm encoding
cuts the alarm's record cost from 50 bytes to 20 and the record from 194 to
76 bytes, which still fits a pre-shelf 128-byte card's 112-byte payload.

**Cost.** Thresholds persist rounded to three significant digits (1234
counts stores as 1230); a threshold not on that resolution snaps when
stored. Steps no longer survive a power cycle (SCPI `alarm_step` resets to
the screen default too). The old 232-byte 0.2.6-rc1 card is still skipped by
length. Tests: `test_settings`, `test_panel`, `test_app` (compact
rounding, validation, persistence) and `scripts/record-map.py --check` in
`make check`.

## 2026-12-30: Options rail count, and the ALARM button inside and outside the alarm rail

**Decision.** Follow-up after the owner saw the feedback pass on the meter:

- **MORE counts Options rails linked by MORE, not every page behind them.**
  DC volts has two Options rails (Speed, Beeper, Theme, then dBm REF and
  ALARM), so MORE reads **1/2**, not 1/3. `page_more_walk` follows only
  `PANEL_PAGE` rows whose slot is `PANEL_PAGE_VALUE_MORE`; the alarm's rail
  is opened by the ALARM row and is not part of the count. The last rail has
  no MORE, so **2/2** never appears.
- **The alarm rail's ALARM row is the switch.** It shows **OFF**/**ON**
  (the setting's own text, `uivalue_text`); only the Options rail's ALARM
  link shows the threshold when armed (**OFF** when not).
- **The Options ALARM link shows the sign.** With SIGN set to **±**, the
  threshold carries a **±** prefix ("±4.5V"); with **+** it is the bare value
  ("4.5V"). `alarm_state_text` builds it; the THRES row inside the alarm rail
  stays the bare threshold.

**Why.** The owner read 1/3 against the two rails they could see in DC volts,
and inside the alarm rail the switch should say whether it is ON, not repeat
the threshold; the sign belongs where the alarm is summarized.

**Cost.** No record-format change. `page_more_walk` is the same walk with the
MORE-slot filter; `alarm_state_text` adds the sign prefix. Tests:
`test_panel` (1/2 counts and no second MORE, the alarm rail's ON/OFF row,
the Options ALARM button's OFF/threshold/±) and `scenarios/alarm.sim`,
`panel-keys.sim`, `features.sim`; flash numbers in `docs/flash-budget.md`.

## 2026-12-29: Options, button values, page counts, the top-bar alarm and Utility's power-up row

**Decision.** After the first hands-on run of the threshold alarm, the owner
set the conventions the panel framework follows from here on:

- **F5 is Options, not More.** Every screen's F5 page is **Options**; **More**
  is kept for the pages inside Options, so documentation says "Current →
  Options → ..." and "More" only means another page of options.
- **Buttons show their value, never a ">" arrow.** **REL** reads **OFF** or
  the offset itself in its unit ("50uV", "1.5kV", "1.23kOhm", "25°C"; four
  significant digits, trailing zeros dropped, prefix bumped when rounding
  would print "1000mV": `fmt_si_prec` in `app.c`). The Options rail's
  **ALARM** reads **OFF** or the threshold ("5.0V"); the alarm rail's own
  **ALARM** row is the switch and reads **OFF**/**ON** (2026-12-30 above).
  A **MORE** row reads its place among the Options rails; the last rail has
  no MORE row, so **2/2** is never shown. The count walks the available
  MORE-linked rails from the first-level page (`page_more_walk`,
  `page_more_text` in `panel.c`): the first level and its second level, so
  the first level's MORE shows **1/2**. The alarm's own rail is opened by
  the ALARM row, not by MORE, and is not counted. The row's
  `slot` chooses what a `PANEL_PAGE` row shows (`PANEL_PAGE_VALUE_NONE`
  blank, `PANEL_PAGE_VALUE_MORE` the rail count, `PANEL_PAGE_VALUE_ALARM`
  the alarm's state); it does not hard-code a page id.
- **AT PWR leaves the Options rail.** The power-up preference is an overall
  setting, so `MI_ALARM_PWR` is visible in Utility as **ALARM ARMED AT POWER
  UP** (it can afford the longer label there, with a divider before it); the
  four per-screen alarm rows stay hidden in Utility. The SCPI name
  `alarm_powerup` is unchanged and still whole-meter.
- **The top-bar alarm marker is a temporary green A.** `ui_set_alarm()` in
  `lib/ui/ui.c` draws a green **A** (`theme.ok`) in the top bar, just left
  of the battery gauge, or at the right edge when the gauge is off; text on
  the right of the bar (`bar_right()`) shifts left to make room. It is set
  in `app_build_view` when the screen's alarm is armed and not in dual or
  power mode, so it appears on every screen. The owner wants a ringing-bell
  glyph (U+1F56D) and raised switching the label font from Liberation Sans
  to Fira Mono (both SIL OFL); Liberation Sans lacks the glyph and the font
  switch needs rendered comparisons and flash numbers, so the glyph/font
  question is deferred to issue #91 and the **A** stands in until then.
- **The alarm is independent of the Beeper setting.** `alarm_sound()` no
  longer checks `a->beeper`: turning key beeps off must not silently disable
  an armed alarm. Continuity still owns the beeper gate on its screen, and
  the alarm stays quiet in dual display and power as before.
- **The alarm keeps working in Graph and Histogram.** `alarm_sound()` runs
  from `app_step` whatever the view, and the top-bar **A** stays visible;
  this is documented in `features.md` and tested.
- **Rails compact and hide empty pages.** The rows that are there fill the
  soft keys from F1 and BACK/EXIT keeps F5 (`rail_row_index`), so an
  unavailable row leaves no gap: on frequency and ohms ALARM moves to F1.
  A `PANEL_PAGE` row is unavailable when its target page has no content
  (`page_has_content`: only blank rows, BACK or EXIT), so continuity and
  diode have no MORE row at all, and the cursor steps over every empty key.

**Why.** The ">" arrow was unprofessional and hid what a button did; the
value itself (`OFF`, `50uV`, `5.0V`) says both whether it is on and what
it is set to. `Options` is clearer in prose than `More` and frees `More`
for its natural meaning inside the menu. A global power-up preference does
not belong on per-screen rails. Showing the alarm's state in the top bar
makes an armed alarm visible from any view, and decoupling it from the
Beeper setting removes a silent failure mode. Compaction keeps keys useful
instead of leaving holes, and hiding a MORE that leads to nothing is the
honest choice.

**Cost.** No record-format change. The top-bar **A** is temporary until
issue #91 settles the glyph/font. Code grows by the MORE-chain walk, the rail
compaction and REL's compact formatting; flash numbers are in
`docs/flash-budget.md`. Tests: `test_panel` (rail counts, compaction, no
">", no last-rail number, AT PWR gone), `test_app` (Options label, REL offset text,
alarm independent of Beeper, alarm in graph/histogram, Utility's power-up
row), `test_ui` (the **A**'s position with and without the battery gauge)
and updated scenarios.

## 2026-12-29: a rail of more than four rows overflows to MORE on the fourth key

**Decision.** A rail holds five keys and **BACK** takes the last, so four
rows fit beside it. When a rail has more than four shared items, the first
three stay on the rail and **MORE** on the fourth key opens a second level
with the rest (up to four rows and **BACK**) - the rule the owner set for the
alarm. On DC volts the common rail is SPEED, BEEPER, THEME, MORE, BACK;
MORE opens dBm REF, ALARM, (blank), BACK. On the current functions
INPUT, SPEED, THEME, MORE, BACK; MORE opens BEEPER, ALARM, (blank), BACK.
(The alarm's power-up row was on these second levels at first; the newer
entry above moved it to Utility and compacted the rails.)

**Why.** The common rail had four items (speed, beeper, theme, dBm
reference) and the alarm adds two more (alarm and its power-up row). A
second level is already the framework's page mechanism (`PANEL_PAGE`): MORE
is a row, not a new engine, and the three most-used rows stay one press
away. The dBm reference moved with the overflow, from the fourth key to the
second level, so the row that only matters in volts is no longer the one
pushing others out.

**Cost.** One extra press to the dBm reference and the alarm; two page
tables and page ids (`PAGE_MORE2`, `PAGE_CURRENT2`). The current functions
kept the jack first and moved the beeper to their second level to make room.
The rule is in the user guide (docs/features.md) and the developer guide
(5b).

## 2026-12-29: the threshold alarm, named alarm, on the panel engine

**Decision.** The old "buzz" work is implemented as **alarm**: the old name
was dropped for clarity (it also collided with the 10 A duty warning's alarm
beep, renamed in its own change). `lib/app/alarm.[ch]` holds the nine-screen
table (DC volts, AC volts, DC current, AC current, ohms shared by the two
ohm screens, capacitance, frequency rate, frequency period, temperature),
the per-screen state, the hysteresis and the tone. Its rows are five settings
in the table (`uivalue.c`): `alarm_armed`, `alarm_threshold`,
`alarm_step`, `alarm_sign`, `alarm_powerup`; the four per-screen rows
are hidden from the Utility menu (`menu_item_visible`) and reached on the
alarm rail (F5 -> MORE -> ALARM), while `alarm_powerup` is an overall
Utility row (see the newer entry above); all get their SCPI names from the
same table and
`setreg.c`'s `order[]`. The alarm owns the beeper gate like continuity
does, and stays quiet in dual display and power. It compares the displayed
reading in the screen's base unit (REL applied; period uses the reciprocal;
temperature always °C even when the display shows °F or K; an AC/ACI/CAP
reading below the LOW floor counts as zero; an overload or no reading is
quiet), rounds to counts, trips at the threshold and holds until a band below
it (1 % of the threshold, at least 2 counts, never more than 25 % of it). A
threshold of zero disarms the screen. **THRES** is a step grid, not a fixed
list: zero, every multiple of the screen's **STEP** up to its ceiling (the
ceiling kept even when STEP does not divide it), plus the current threshold
when it is off-grid. STEP picks a decade of the screen's own unit from the
screen's ladder, defaulting to one that divides the default threshold. The
armed bits come back at power-on unless ALARM ARMED AT POWER UP (Utility) is off. The sign
row appears only on screens that read negative (DC volts, DC current,
temperature): positive side only, or either side.

**Storage.** The alarm block is appended at 144..193 (50 bytes: nine
thresholds u32 LE at 144..179, nine step indices at 180..188, armed bits u16
LE at 189..190, sign bits u16 LE at 191..192, power-up flag at 193) with
**no version bump and no record-size change** (version 1, 256-byte store
slot, 240-byte payload); `SETTINGS_FULL_LEN` goes from 144 to 194 and 46
bytes remain free (194..239). The sign bits are u16, not u8, because
temperature is the ninth screen (bit 8). Older/shorter records leave the
alarm at its defaults. The 0.2.6-rc1 record is exactly 232 bytes with old
eight-shelf data at 56..231, overlapping both the new shelves and the alarm
block, so both reads are gated on `len != 232` (`OLD_EIGHT_SHELF_LEN`,
with a static assert keeping `SETTINGS_FULL_LEN` from ever being 232
again). The thresholds are stored per screen, not per function, because ohms
shares two functions and frequency has two screens.

**Why.** A threshold alarm is a universal measuring-screen feature, not a
bespoke submenu: the panel framework already gives every screen a rail, a
box and settings rows, so one table row per screen is the whole feature.
Naming it "alarm" matches the front panel and the SCPI/service vocabulary;
"buzz" was ambiguous with the 10 A warning. The block is appended, not
versioned, because the record already grows by length and the 0.2.6-rc1
eight-shelf layout was the one collision to guard against. The threshold is a
step grid rather than the old work's fixed ladder of preset values: a fixed
list cannot reach an arbitrary threshold, while a decade STEP gives a coarse
sweep of the range in a few presses and a fine STEP lands on a value. Zero
first is the unambiguous "off".

**What is deliberately not in this change.** Continuity and diode have no
alarm screen. Continuity's beeper already means "below the continuity
threshold" (50 Ω default) and the diode beep is one edge per forward
junction (0.7 V), so neither is the "above a threshold" alarm this first
change implements; replacing their keys with a first-class alarm needs a
direction setting ("lower than") and is a separate follow-up. Dual display
and power have no alarm (the primary reading owns the screen). The SCPI
surface is the settings names only - no dedicated `VOLTage:ALARm` commands
yet.

**Cost.** 50 bytes of the settings record (46 still free); the alarm arrays
in `app_t` (51 bytes); flash difference measured in `docs/flash-budget.md`.
Tests: the alarm unit tests in `test_app` (defaults, hysteresis, REL/sign,
period, record round trip and validation, SCPI names, power-up, keys,
continuity/dual/power gates, choices/options), `test_panel` for the rails and
overflow, and `scenarios/alarm.sim`.

## 2026-12-29: four shelves a function, so the settings record has room

**Decision.** Each function's own settings array is four int16 slots, not
eight (`PANEL_NSLOT` = 4 in `lib/app/panel.h`). The settings record is 144
bytes (56 preferences + 11 x 4 x 2 shelves), still in a 256-byte store
record, still version 1. Bytes 144..239 (96 bytes) are free at this step
for the next shared settings: append them after the shelves and read them
only when the record is long enough. This is the first step on issue #74.

**Why.** The eight shelves a function were 176 of the record's 240 payload
bytes and no shipped row uses any of them; only 8 bytes were left for a new
shared setting, and the threshold alarm needs about 48. Halving the shelves
keeps 44 shelves, more than the planned per-function features ask for, and
leaves 96 bytes for shared settings. Growing the store record to 512 bytes
was rejected for now: a 512-byte scan does not see 256-byte records, so
every meter's existing preferences would need a migration and the boot would
carry a third layout. Shrinking the card in place needs neither: an older
232-byte record still loads, and the previous 0.2.6-rc1 firmware can still
read this card's 56 preference bytes (its shelf read is gated on a length
this card does not reach), so going back a version keeps the preferences.

**Cost.** A function has four own numbers rather than eight (88 bytes less
RAM). An older 232-byte card's bytes 56..143 would be read as the new shelves
and are zero in every field build; its bytes past 144 would be ignored. (The
threshold alarm change later appends its block at 144..193 and gates both the
shelf and alarm reads on `len != 232`, so that old card is skipped for both;
see the entry above.)

## 2026-12-28: the panel framework's keys, after the first hands-on run

Six defects came out of using the meter on `feature/experimental-table-system`
(the panel framework branch): the modal's keys, the Range key, the themes'
highlight, the dBm reference's box and the speed's order. All six were
defects in code that had never shipped - the framework was new on the branch
- so the write-ups of them are gone and what survives is the decisions
below. The framework's own description is
[ui-panel-framework.md](ui-panel-framework.md); the code is in
`lib/app/panel.c`, `lib/app/uivalue.c` and `lib/ui/ui.c`.

### A modal belongs to the key that opened it

**Decision.** The key that opened the modal cycles its choices. Any other
soft key closes the modal and does nothing else, the way F5 does. The arrows
(UP/DOWN) cycle the choices: they are the modal's cursor.

**Why.** The modal remembered the key that opened it (`app_t.panel_owner`)
and never read it, so F1..F4 all cycled whatever modal was open. A modal
that belongs to one key is the only way the user can tell which key will
change the value under the cursor.

**Cost.** One comparison in the picker's key branch (`panel_key()`).

### The Range key is the row's own key

**Decision.** The Range key (LEFT; this meter has no separate Left and
Right key) acts on the row under the cursor exactly as that row's own key
would: it opens the row's box, or steps a row that has no list, and it
carries out BACK. With a modal open it closes it. In a full page F4 still
steps down.

**Why.** It was a stepper - "the row under the cursor, one step down" -
which meant it never opened a row's box and never carried out BACK. There is
no other key on this meter that could do the row's own job.

**Cost.** The row's own action is one function now (`row_activate()`), and
the arrows in a rail are the cursor.

### A choice's number is not the setting's value

**Decision.** A row says which value a choice stands for, and which choice
a value is (`uivalue_choice_value()`, `uivalue_choice_index()`). The picker
never assumes that the value is the index.

**Why.** The picker indexed the choices with the value, so a list could only
be shown in value order. The speed's list is shown **HIGH, MID, LOW, VLO,
ULO**, which is not the value order (the values run LOW, MID, HIGH, VLO,
ULO). The stored value and the settings record do not change.

**Cost.** Two small functions in `lib/app/uivalue.c`.

**SCPI keeps the value order.** The option list SCPI prints for SPEED is the
value order, not the display order: a script reads that list to set values,
and the values are what it sets.

### A row says what it needs of the board

**Decision.** A row can need something of the board to mean anything
(`PANEL_NEED_VOLTS`, `PANEL_NEED_AJACK`). A row that does not apply is not
drawn, and the cursor steps over it, as it steps over an empty row.

**Why.** The dBm reference is the volts' business - the dBm maths is volts
only - but it was on the common page of every screen. On the other screens
its key is blank and BACK keeps its own.

**Cost.** One byte in the row descriptor.

### The theme's accent is the highlight

**Decision.** The current item - the selected row of a menu, the chosen
choice in a modal, the soft key under the cursor in a rail - is drawn in
`theme_t.accent`. Every theme's accent must stand clear of that theme's own
text. The five themes where it was the same colour as the soft key labels
or the chrome text (dark, amber, synthwave, studio, phosphor) have a new
accent; stock, paper and bench keep theirs.

**Why.** The theme had no colour of its own for the current item, so it
borrowed the accent - the units' and the values' colour - and in five themes
that was one of the ordinary texts, so the current item did not stand out.

**Cost.** No flash. The consequence is that in those five themes the units
and the values are recoloured with it: the accent is one colour, and it is
the current item's.

### A row whose list is a table of numbers has a box of its own

**Decision.** A row whose list is a table of numbers (`UVF_OHM16`) has
choices like the others: the count is the table's length, and the name of a
choice is the text the row's own value shows ("600 Ω"). There is no second
table of names to keep.

**Why.** The dBm reference had seventeen impedances and no modal at all,
because `uivalue_choices()` only knew the two list formats it was written
for.

**Cost.** A case in `uivalue_choices()`.

### The box is given exactly the window it draws

**Decision.** The modal draws six choices at once and scrolls a longer list
so the choice under the cursor is always in it. The rule is one function
(`ui_modal_first()`), used by the box itself and by the panel when it builds
the names; the panel hands the box exactly the window the box will draw.

**Why.** The panel used to hand the box the first `PANEL_MAXROWS` (twelve)
names and the full count, so a list longer than twelve stopped at the end of
what it was given: the dBm reference's 800 to 8000 ohms cycled round and
showed on the soft key, but were never drawn in the box. Found on the meter
on 2026-12-29, in the first run of the fixed build. Handing over a window
instead of a truncated list means no length can be cut short, and the two
places cannot drift apart.

**Cost.** Six name buffers on the stack instead of twelve, and one small
function.

## The rule of thumb behind them

The app reaches the panel only through `panel_key()`, and every one of
these decisions is a rule about *what a key means* rather than a new key or
a new screen. The same key means the same thing everywhere, and a key that
does not belong to what is on screen closes it rather than changing it.