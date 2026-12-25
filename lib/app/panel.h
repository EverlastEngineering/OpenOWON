/* The panel framework: a menu for a function, and the modal picker that can
 * sit over it.
 *
 * The Utility menu (menu.c) is one big switch: every row's value and every
 * row's change is a case of it, so a new row costs code wherever it lives,
 * and a second menu (the Buzz submenu, the calibration page) is another
 * bespoke screen with its own key handler and its own drawing.
 *
 * A panel is the opposite. A *page* is a table of rows; a row is a label, a
 * kind and where its value lives. The value of a row that is the meter's own
 * state (the input jack, the speed) is a *hook*: the hook says what its
 * choices are and knows how to set itself, so the engine can show it, step
 * it and put it in the modal without knowing what it is. A row of anything
 * else keeps its value in the function's own settings array, so it costs no
 * code at all, only its table entry and its label.
 *
 * A page is shown either as a full page (the measurement is covered) or as
 * a *rail* (the rows go in the softkeys and the measurement stays on screen
 * and keeps updating - what the Buzz submenu does by hand).
 *
 * docs/ui-panel-framework.md has the design, the measured costs and the
 * open questions.
 */
#ifndef APP_PANEL_H
#define APP_PANEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "platform.h"
#include "ui.h"

struct app;

/* One of a row's choices: a name to show and the value it stands for. */
typedef struct { const char *name; int16_t value; } panel_choice_t;

/* What a row is. */
typedef enum {
    PANEL_CHOICE = 0,  /* the value is one of the row's choices */
    PANEL_NUM,         /* a number: min..max, a step per press */
    PANEL_HOOK,        /* the meter's own state (a hook) */
    PANEL_INFO,        /* read-only: the row's own text */
    PANEL_PAGE,        /* opens another page: a second or third level */
    PANEL_BACK,        /* back one level */
    PANEL_EXIT         /* close the panel */
} panel_kind_t;

/* A row of a page. */
typedef struct {
    const char *label;          /* the row's label */
    const panel_choice_t *choices;  /* the choices: the modal's list (may be NULL) */
    uint8_t kind;               /* a panel_kind_t */
    uint8_t slot;               /* the setting slot, or the hook id */
    int16_t min, max;           /* PANEL_NUM: the range */
    int16_t step;               /* PANEL_NUM: the step per press */
    uint8_t page;               /* PANEL_PAGE: the page to open */
} panel_row_t;

/* How a page is shown. */
typedef enum {
    PANEL_VIEW_FULL = 0,   /* the page replaces the screen (a page of rows) */
    PANEL_VIEW_RAIL        /* the rows go in the softkeys; the measurement
                           * stays on screen and keeps updating (docs/
                           * ui-panel-framework.md). The Buzz submenu did
                           * this by hand. */
} panel_view_t;

/* What the board must have for a page to make sense: a page of choices the
 * meter cannot offer is no page at all. */
typedef enum {
    PANEL_NEED_NONE = 0,
    PANEL_NEED_AJACK         /* the A jack for the current functions */
} panel_need_t;

/* A page: a list of rows with a title. `owner` is the function the page
 * belongs to; PANEL_ANY is a page every function gets. */
typedef struct {
    const char *title;
    const panel_row_t *rows;
    uint8_t nrows;
    uint8_t owner;
    uint8_t need;              /* a panel_need_t */
    uint8_t view;              /* a panel_view_t */
} panel_page_t;

/* The rows whose value is the meter's own, not a setting. A hook says what
 * its choices are and knows how to set itself, so the engine can show it,
 * step it and put it in the modal without knowing what it is. Each hook
 * costs a little code, so keep them few. */
typedef enum {
    PANEL_H_NONE = 0,
    PANEL_H_INPUT,       /* the jack: mA or A (the current functions) */
    PANEL_H_RANGE        /* the range, read-only */
} panel_hook_t;

/* A hook's choices and its value. */
const panel_choice_t *panel_hook_choices(uint8_t hook);
int16_t panel_hook_value(const struct app *a, uint8_t hook);
void panel_hook_set(struct app *a, uint8_t hook, int16_t value);

#define PANEL_ANY   0xffu        /* a page every function gets */
#define PANEL_NONE  0xffu        /* no such page */
#define PANEL_NSLOT 8             /* settings a function may have */
#define PANEL_STACK 3             /* how deep the pages nest */
#define PANEL_MAXROWS 12          /* rows on the page at once */
#define PANEL_RAIL_ROWS 5         /* a rail: F1..F5, one row each */

/* The pages. Page 0 is unused, so a page id of 0 means "none". The table is
 * a pointer so that a test can offer pages of its own. */
extern const panel_page_t *panel_pages;
extern uint8_t panel_npages;

/* The page F5 opens for the function being measured: its own, or the common
 * one, or none (PANEL_NONE) when the board cannot offer it. */
uint8_t panel_page_for(const struct app *a);

/* How the open page is shown (a panel_view_t). */
uint8_t panel_view(const struct app *a);

/* The rail: the label and the value of the row on soft key i (0..4), and
 * whether there is one. A rail page puts its rows in the softkeys and
 * leaves the measurement on screen. */
bool panel_rail_row(const struct app *a, int i, const char **label, char *value, size_t cap);
/* The soft key under the cursor (a rail page), 0..4. */
int panel_rail_cursor(const struct app *a);

/* Open a page (the first level) and close the panel. */
bool panel_open(struct app *a, uint8_t page);
void panel_close(struct app *a);

/* Keys while a panel is open. True when the panel took the key; false when
 * the key closes it and belongs to the screen below (as the Utility menu
 * does it). */
bool panel_key(struct app *a, app_key_t k);

/* Draw the page over the screen. */
void panel_draw(const struct app *a, fb_t *f, const theme_t *th,
                const softkey_t *keys, int nkeys);
/* Draw the modal over whatever is on screen (a rail page keeps the
 * measurement, and the modal sits over it). */
void panel_draw_picker(const struct app *a, fb_t *f, const theme_t *th);

/* The modal picker: the choices it offers (the row's names) and the one
 * under the cursor. */
int panel_pick_count(const struct app *a);
const char *panel_pick_name(const struct app *a, int i);

#endif
