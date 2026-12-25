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

The rail's keys are its rows: F1..F4 act on their own row (change it by
one), and the arrows are the cursor (UP/DOWN move it, LEFT/RIGHT change the
row under it). F5 goes back. A row with no label is an empty button: the
softkey is drawn blank and does nothing, which is how a row is reserved
before it is written.

A rail page holds four rows; a full page holds as many as fit on the
screen (about twelve). So the choice is: a short menu of things you adjust
while measuring (rail), or a long list of settings (full page).

### The picker (the modal)

`PANEL_PICK` opens a modal box over the page: the choices, with the current
one under the cursor. It is the one modal the framework has, and it is
generic: any row can offer a list of choices. The Buzz feature's two modals
(the step ladder and the view modes) are exactly this shape, so they can
move onto it.

## What it costs

Measured on the `xdm1241-ui` image, on top of the merged stack (Bob's eight
PRs and ours, 128,304 bytes):

| | bytes |
| --- | --- |
| the engine alone: the key handler, the page drawing, the wiring, the settings array | 1,784 |
| of which the modal picker (once, for every picker row) | 464 |
| of which the rail mode (its key handling, once, for every rail page) | 160 |
| the current functions' page (a title and four rows) | 88 |
| a second function's page over the same rows | 48 (the title and the descriptor) |
| a second function's *rail* page over the same rows | 64 |
| a page with four generic rows | 176 (about 35 a row: a 20-byte descriptor and the label) |
| **the whole branch: the engine, the rail mode and two pages** | **2,424** |

RAM: 220 bytes (176 for the settings - 11 functions x 8 slots x 2 - and 8
for the state).

So the order is: **about 2.4 KB once** (the engine, its modal and its rail
mode), and then **about 35 bytes a row**, and **nothing at all** for a row
that is data. A function with a four-row menu of generic rows costs less
than a single bespoke modal.

And the second function's menu is the cheapest thing of all: **48 bytes**
for a full page, **64** for a rail page, over the same rows. That is the
scalability answer: ten functions with a menu of their own is about 600
bytes of tables, not ten bespoke screens.

The engine is not free, and it should not have to be: it replaces the Buzz
submenu and its two modals, which are written by hand.

## What ships in this branch

One real consumer: the **DC and AC current** functions get a **rail** page
with the **INPUT** row, the mA jack or the A jack.

- F5 on the current screens is now **More**, and the rail opens over the
  measurement: the reading stays on screen and keeps updating, and the
  softkeys become INPUT, (empty), (empty), (empty), BACK.
- F1 switches the jack, and the number changes as you watch.
- The jack is on screen without opening anything: the range line says
  "500 mA" or "5 A".
- A board with no A jack (the XDM1041's AC current) keeps the old F5, and
  the page is not offered.
- While **SAVE KEY** is on, F5 still saves; the page is not reachable then
  (see the open questions).

<img src="screens/panel-dc-current.png" width="480" alt="The DC current rail">


Everything else is unchanged: the Utility menu, the Buzz work, the other
functions' F5.

## Open questions

These are the decisions the framework needs before more functions use it.

1. **What happens to the F5 shortcut?** Today F5 is SPEED (by default),
   BEEPER or THEME, chosen in Utility → F5 key. If F5 is "More" on a
   function, the shortcut has nowhere to live. The natural answer is a
   common page that every function's menu opens onto: SPEED, BEEPER and
   THEME become rows of a page that is paid for once. The question is
   whether the Utility → F5 key setting survives (as "which rows the common
   page shows"?) or goes away.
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
   page, a sub-page, a sub-sub-page). The Buzz submenu wants two levels of
   its own (the submenu, and the modal over it). Is three enough?
6. **The Buzz feature's bespoke screens.** Its submenu, its step ladder and
   its view-modes modal are hand-written. Moving them onto the framework
   would save their flash (they are the same shape as the picker and the
   page) and would make the alarm's settings per function for free. That is
   the framework's first real test, and it is the other agent's work: it
   should be done as one change, not two.
7. **The rail's empty rows.** SPEED, BEEPER and THEME are the meter's own
   state, so each needs a hook (a case in a switch) to act on it, and each
   hook costs code. The alternative is a row kind that names a field in the
   app (the speed is a byte, the theme an index, the beeper a flag), which
   would make all three rows free. This is the same question as (1), seen
   from the rail.
8. **The common page's rows are hooks.** SPEED, BEEPER and THEME are the
   meter's own state, so each is a hook, and each costs code. The cheaper
   way is for the common page's rows to *be* the settings they change (the
   speed is already a byte in the app; the theme an index; the beeper a
   flag) - but then the page would need a way to name a field in the app
   rather than a slot in `pset`. A third row kind, "a named app field",
   would cover all three at once.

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