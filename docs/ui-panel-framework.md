# The panel framework: a menu of your own, for every function

*Why: F5 is a different key on every screen, and every feature that wants a
menu brings its own. The framework makes the second level of menu a thing the
UI has once, so a function gets one for the price of a table.*

## The problem

Three separate wants, one cause.

1. **F5 should be "More" everywhere.** On the measure screen F5 means five
   different things: it saves a reading (when SAVE KEY is on), it picks the
   mA or A input (current), it steps the dBm reference impedance (volts in
   dBm), it is the SPEED/BEEPER/THEME shortcut (everywhere else), and it ends
   dual display. The manual has to list all of it.
2. **A function wants a menu of its own.** The Buzz alarm (defect 0038) is the
   first: a submenu of four rows plus a back button, and two modals over the
   measurement screen. It is written from scratch, with its own key handler
   and its own drawing.
3. **The cost has to scale.** If every function's menu is bespoke, then every
   function's menu is another few hundred lines and another kilobyte of
   flash. The image had 4.6 KB of headroom once; it has about 54 KB now
   (docs/flash-budget.md), which is enough for one more bespoke menu but not
   for ten.

The framework answers all three at once: the engine is paid for once, and
after that a function's menu is a table.

## The model

### A page

A page is a list of rows with a title. It belongs to a function (the DC volts
page) or to every function (a common page). A page may need something the
board has to offer (the current functions' page needs the A jack); without
it, the page is not offered at all.

```c
typedef struct {
    const char *title;
    const panel_row_t *rows;
    uint8_t nrows;
    uint8_t owner;      /* the function; PANEL_ANY for a common page */
    uint8_t need;       /* PANEL_NEED_AJACK and friends */
} panel_page_t;
```

### A row

A row is a label, a kind, and where its value lives.

| Kind | The value | Changing it |
| --- | --- | --- |
| `PANEL_BOOL` | ON / OFF | flips |
| `PANEL_ENUM` | one name out of the row's list | steps through the list |
| `PANEL_NUM` | a number, min..max, step | steps, and stops at the ends |
| `PANEL_INFO` | the row's own text | read-only |
| `PANEL_HOOK` | the meter's own state (the input, the range) | a case in one switch |
| `PANEL_PAGE` | ">" | opens another page: a second or third level |
| `PANEL_PICK` | the current choice | opens the modal picker |

The first four kinds are **generic**: the value lives in the function's own
settings array (`app.pset[fn][slot]`), so a row of them costs no code at all,
only its table entry and its label. That is the whole point: the code grows
only for a new *kind*, never for a new row.

`PANEL_HOOK` is the escape hatch for rows that are about the meter's own
state rather than a setting (the mA/A input, the range). Each hook is a case
in one switch, so it costs code - keep them few.

### The settings

Every function has eight settings of its own (`app.pset[MEAS_NFUNC][8]`,
`int16_t`): 176 bytes of RAM for the whole meter. They are per function, so
the DC volts alarm and the capacitance alarm do not share a setting. They
live in RAM only for now; persisting them needs a place in the settings
record (see the open questions).

### The keys

The keys are the Utility menu's, so the meter's two menus feel the same:

| Key | In a panel |
| --- | --- |
| UP / F1 | the row above |
| DOWN / F2 | the row below |
| RIGHT / F3 | change the row (+1) |
| LEFT / F4 | change the row (-1) |
| F5 | back: out of the picker, then out of the sub-page, then out of the panel |
| any other key | the panel closes and the key does its usual job |

The rail shows `Up`, `Down`, `+`, `-`, `Back` while a panel is open.

### How a page is shown

A page is shown in one of two ways, and the page says which:

| | The screen | The rows |
| --- | --- | --- |
| `PANEL_VIEW_FULL` | the page replaces the measurement | a list of rows with a cursor |
| `PANEL_VIEW_RAIL` | **the measurement stays**, and keeps updating | the softkeys: F1..F4, and F5 goes back |

The rail is the one to use when the point of the menu is to change something
*while watching the reading*: the output is live behind the buttons, so you
can step a setting and see the number move. It is also what the Buzz
submenu does by hand today (BUZZ / THRES / STEP / SIGN / BACK in the
softkeys, the reading still on screen), so the framework does not have to
invent a new idea - it has to make that idea reusable.

The rail's keys are its rows: **F1..F5 act on their own row**, and the
arrows are the cursor (UP/DOWN move it, LEFT/RIGHT change the row under it).
A row with no label is an empty button: the softkey is drawn blank and does
nothing, which is how a row is reserved before it is written.

Because the rows are laid out in the soft keys in order, the last key can be
a row like any other, so a page can end with **BACK** (back one level),
**EXIT** (close the panel) or **MORE** (open the next rail). A rail holds
five rows; a full page holds as many as fit on the screen (about twelve).
So the choice is: a short menu of things you adjust while measuring (rail),
or a long list of settings (full page).

A tree of rails falls out of this:

```
Rail2 (DC volts)     SPEED  THEME  BUZZ  EXIT  MORE
  -> BuzzRail        BUZZ  THRES  STEP  SIGN  BACK
  -> Rail3 (SETTINGS) BEEPER  AT PWR  dB REF  EXIT  BACK

Rail2 (DC current)   INPUT  SPEED  THEME  BUZZ  MORE
```

Each rail is a page; each page is a table; the soft keys are the rows in
order; **MORE** is a row that opens a page, **BACK** goes back a level, and
**EXIT** closes the panel.

The rails **pack** their rows: a row the screen does not have (the sign row
only means something where the reading can go negative) leaves the *last*
key empty rather than a hole in the middle, so the keys a user reads are
always the first ones.

### The picker (the modal)

The modal is a box over the screen: the choices, with the current one under
the cursor. It moves the value as the cursor moves, so the effect is seen at
once, and it works over a full page and over a rail alike (over the rail it
sits on the measurement, which keeps showing).

Its keys (2026-12-25, from using it):

| Key | In the modal |
| --- | --- |
| the key that opened it | cycles to the next choice (and round at the ends) |
| UP / DOWN | cycle back and on, round at the ends |
| LEFT (the Range key) | take the highlighted choice and close |
| F5 | close |

The box sits **below the reading**, so the number stays visible while the
choice is made; a list too long for the space moves up to fit. Its title is
the label of the row that opened it ("INPUT"), so the box says what it is
about. A list longer than the box holds **scrolls**: the row under the
cursor stays in view, which is what the alarm's threshold list (the ladder,
the top range and the value as it is now) and the dBm reference list need.

In a rail with no modal open, the arrows do nothing: the softkeys are the
way in, and a row is only ever chosen by its own key.

## What it costs

Measured on the `xdm1241-ui` image, on top of the merged stack (Bob's eight
PRs and ours, 128,304 bytes):

| | bytes |
| --- | --- |
| the engine alone: the key handler, the page drawing, the wiring, the settings array | 2,216 |
| of which the modal (once, for every row that has a list) | 480 |
| of which the rail mode (its key handling, once, for every rail page) | 168 |
| the current functions' page (a title and five rows) | 168 |
| a second function's page over the same rows | 48 (the title and the descriptor) |
| a page with four generic rows | 176 (about 35 a row: a 20-byte descriptor and the label) |
| **the engine, the rail mode and two pages** | **2,696** |

RAM: 220 bytes (176 for the settings - 11 functions x 8 slots x 2 - and 8
for the state).

So the order is: **about 2.7 KB once** (the engine, its modal and its rail
mode), and then **about 35 bytes a row**, and **nothing at all** for a row
that is data. A function with a four-row menu of generic rows costs less
than a single bespoke modal.

And the second function's menu is the cheapest thing of all: **48 bytes**
for a full page, **64** for a rail page, over the same rows. That is the
scalability answer: ten functions with a menu of their own is about 600
bytes of tables, not ten bespoke screens.

**With the alarm on it**, the whole branch is **137,356 bytes** on the
`xdm1241-ui` image (the merged stack is 128,304), so the framework and the
threshold alarm together cost **9,052 bytes**, of which the alarm's own
tables are about 500 (nine screens x a row of six fields) and its names
over SCPI (22 of them) about 1,000. The rest is the engine and the pages.

The engine is not free, and it should not have to be: it replaces the Buzz
submenu and its two modals, which are written by hand.

## What ships in this branch

Two real consumers: the **threshold alarm** (B64) and the **DC and AC
current** functions' input.

### The rails

Every function with something to set gets a rail, and F5 is **More** on all
of them:

| screen | the rail (F1..F5) |
| --- | --- |
| DC volts, AC volts, ohms, capacitance, frequency, temperature | SPEED, THEME, BUZZ, EXIT, MORE |
| DC current, AC current | INPUT, SPEED, THEME, BUZZ, MORE |
| continuity, diode | none: they keep the old F5 (the shortcut) |

- The rail opens **over the measurement**: the reading stays on screen and
  keeps updating, and the softkeys become the rows.
- **MORE** opens the second level (Rail3): BEEPER, AT PWR, dB REF, EXIT,
  BACK - the meter's own settings, the ones that are not the function's.
- **EXIT** closes the panel; the Range key (LEFT) goes back a level and,
  at the first level, closes it.
- A board with no A jack (the XDM1041's AC current) keeps the old F5, and
  the current functions' rail is not offered.
- While **SAVE KEY** is on, F5 still saves; the rail is not reachable then
  (see the open questions).

### The alarm

The **threshold alarm** is the framework's second consumer, and it is the
one that shows what the framework is for: the alarm's own rail (BUZZ,
THRES, STEP, SIGN, BACK) is a table of five rows, and the threshold's
ladder is a list in the modal, not a screen of its own.

- Every screen with an alarm has one (DC and AC volts, DC and AC current,
  ohms, capacitance, both frequency screens and temperature), each with its
  own threshold in its own unit, its own ladder and its own armed state.
- The threshold's modal lists the screen's ladder, the screen's top range
  and the value as it is now, so the user picks a decade and sees where the
  threshold is.
- The sign row is only there where the reading can go negative; the rail
  packs its rows, so the other screens show BUZZ, THRES, STEP, BACK.

<img src="screens/panel-dc-current.png" width="480" alt="The DC current rail">

<img src="screens/panel-input-modal.png" width="480" alt="The input's modal, over the live reading">

## Open questions

These are the decisions the framework needs before more functions use it.

1. **What happens to the F5 shortcut?** **Answered (2026-12-25):** F5 is
   "More" on every screen that has a rail, and the shortcut's three
   settings became rows of that rail (SPEED, THEME, and the BEEPER in the
   second level). The Utility → F5 key setting now chooses what F5 does
   where there is **no** rail (continuity and diode), and OFF turns F5 off
   everywhere - with no rail, because the rail is only reachable with F5.
   The cost of that answer: on most screens the shortcut is now two
   presses (F5, then the row) instead of one.
2. **SAVE KEY and F5 both want the key.** The framework's answer so far:
   SAVE wins and the panel is unreachable while SAVE KEY is on. The better
   answer is a SAVE row in the page, but a row that appears and disappears
   with a setting needs a visibility hook (the Utility menu has one:
   `menu_item_visible`).
3. **Rows that cannot apply.** The A jack may be missing (handled by the
   page's `need`), but a *row* that cannot apply has no home: the rail has
   `key_off` for a softkey, and the page rows have nothing. The A-jack input
   row is the case in point.
4. **Do the per-function settings persist?** They are in RAM now, so a
   function's setting is forgotten at power-off. The settings record has no
   room for eleven functions' worth (docs/settings-storage.md); a scheme
   (only the ones that were changed are written) is needed if they are to
   survive.
5. **How deep do the levels go?** The stack is three deep (a function's
   rail, the alarm's rail, and the second level). The alarm wanted two
   levels of its own (the submenu, and the modal over it), and it has
   them: the modal is not a level. Three is enough for what ships; a
   fourth would cost the same code and a little more stack.
6. **The Buzz feature's bespoke screens.** **Answered (2026-12-25):** the
   alarm is now on the framework - its submenu is a rail, its step ladder
   is a list in the modal, and its settings are per screen (the plan is
   docs/logs/0038a-the-buzz-alarm-on-every-screen.md). Its threshold is a
   count in the screen's own base unit, so the comparison is one multiply
   and one compare.
7. **The rail's empty rows.** **Answered (2026-12-25):** the rows that are
   the meter's own state (SPEED, THEME, BEEPER, the dB reference) are
   hooks, and each costs a case in a switch. The rows that are a setting
   of the function's own cost nothing but their table entry.
8. **The common page's rows are hooks.** The same answer as (7): four
   hooks (SPEED, THEME, BEEPER, the dB reference) cost four cases in a
   switch, and every further screen that wants one of them costs nothing.

## What the open features ask of it

The features in the upstream issues (58 to 72) are the ones the framework
has to carry, so here is what each one asks for and what it costs.

| Issue | What it wants | What the framework gives it |
| --- | --- | --- |
| 58 a chime when the reading settles | a switch, and a tolerance | a choice row (OFF/ON) and a number row |
| 59 the pitch follows the reading | a mode, and settings | a mode is the display side; its settings are rows |
| 60 a different tone for a negative reading | a switch | a choice row |
| 61 a live circuit warning | a switch | a choice row |
| 63 auto-hold re-arms itself | a switch | a choice row |
| 64 component binning | a target, a tolerance, two counters, and a PASS/FAIL display | two number rows (target, tolerance) and a mode for the display |
| 65 watts from a fixed voltage or load | a constant and a row in the power mode's settings | a number row in the power mode's own rail |
| 66 a logic-level readout | a family (1.8 V, 3.3 V, 5 V) and a badge | a choice row with the families in the modal; the badge is the display side |
| 67 a ghost-voltage warning | a switch | a choice row |
| 68 null the leads, and the wire length | a capture, and a gauge | a hook for the capture, a choice row for the gauge |
| 69 peak detect | a mode and a time | a mode; its settings are rows |
| 70 a configurable filter | a kind, a window, a number of samples | a choice row for the kind and the window (the modal shows them all), a number row for the samples |
| 71 dBV, dBu, more reference impedances | two more maths, four more impedances | the impedance list is a choice row's list; the maths is the display side |
| 72 custom scaling and your own unit | a multiplier, an offset, a unit | two number rows and a choice row for the unit (a short fixed list) |

Two things come out of that table.

**The menu axis and the display axis are different.** Most of these
features are a *mode*: PASS/FAIL, HIGH/LOW/FLOAT, the Geiger pitch, a
scaled reading. A mode changes what the big digits say, and that is the
same job MATH does today - it is not the menu's business. The framework
gives a mode its *settings* (its own rail, its own rows) and the mode
itself stays where MATH is. The panel is where a setting lives; the display
is where a reading becomes something else.

**The same menu with different code is cheap.** The component matcher on
ohms and on capacitance is one page with the same rows (target, tolerance),
because the values live in the function's own settings array: the settings
are per function for free. What differs between them is the *behaviour* -
which unit, which limits - and that is one hook, or one case in one switch.
So "the same menu, different code" costs one hook, not a second menu.

## The files

| File | What |
| --- | --- |
| `lib/app/panel.h` | the model: rows, pages, the kinds, the API |
| `lib/app/panel.c` | the engine: the key handler, the values, the drawing |
| `lib/ui/ui.c` | `screen_modal_pick`: the one modal |
| `test/test_panel/` | the engine's own tests (pages of their own, every kind) |
| `scenarios/panel.sim` | the current functions' page, in the simulator |

The page table is a pointer, so a test can offer pages of its own and drive
every kind of row without the meter shipping a page that exists only to be
tested.