/* The panel framework: a second level of menu for a function, and the modal
 * picker that can sit over it.
 *
 * The Utility menu (menu.c) is one big switch: every row's value and every
 * row's change is a case of it, so a new row costs code wherever it lives,
 * and a second menu (the Buzz submenu, the calibration page) is another
 * bespoke screen with its own key handler and its own drawing.
 *
 * A panel is the opposite. A *page* is a table of rows; a row is a label, a
 * kind and a slot. The first kinds are generic: the value lives in the
 * function's own settings array, so a row of them costs no code at all,
 * only its table entry and its label. A row that needs the meter's own
 * state is a PANEL_HOOK (a case in one small switch), a row that opens
 * another page is a PANEL_PAGE (a second or third level), and a row that
 * offers a list of choices is a PANEL_PICK (the modal).
 *
 * So the engine is a one-off: one key handler for every page and every
 * level, one renderer (screen_menu_ex) for every page, F5 to go back a
 * level. After that a function gets a menu for the price of its table.
 *
 * docs/ui-panel-framework.md has the design and the measured costs.
 */
#ifndef APP_PANEL_H
#define APP_PANEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "platform.h"
#include "ui.h"

struct app;

/* What a row is. */
typedef enum {
    PANEL_BOOL = 0,   /* OFF / ON */
    PANEL_ENUM,       /* one name out of the row's list */
    PANEL_NUM,        /* a number: min..max, step per press */
    PANEL_INFO,       /* read-only: the row's own text */
    PANEL_HOOK,       /* the value is the meter's own (a panel_hook_t) */
    PANEL_PAGE,       /* opens another page: a second or third level */
    PANEL_PICK        /* opens the modal picker: a list of choices */
} panel_kind_t;

/* A row of a page. */
typedef struct {
    const char *label;          /* the row's label */
    const char *const *names;   /* the choices (PANEL_ENUM, PANEL_PICK): NULL-terminated */
    uint8_t kind;
    uint8_t slot;               /* the setting slot, or the hook id */
    int16_t min, max;           /* PANEL_NUM: the range */
    int16_t step;               /* PANEL_NUM: the step per press */
    uint8_t page;               /* PANEL_PAGE: the page to open */
} panel_row_t;

/* What the board must have for a page to make sense: a page of choices the
 * meter cannot offer is no page at all. */
typedef enum {
    PANEL_NEED_NONE = 0,
    PANEL_NEED_AJACK         /* the A jack for the current functions */
} panel_need_t;

/* How a page is shown. */
typedef enum {
    PANEL_VIEW_FULL = 0,   /* the page replaces the screen (a page of rows) */
    PANEL_VIEW_RAIL        /* the rows go in the softkeys; the measurement
                           * stays on screen and keeps updating (docs/
                           * ui-panel-framework.md). The Buzz submenu did
                           * this by hand. */
} panel_view_t;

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

/* The rows whose value is the meter's own, not a setting. Each is a case in
 * one switch, so a new one costs code -- keep them few. */
typedef enum {
    PANEL_H_NONE = 0,
    PANEL_H_INPUT,       /* the jack: mA or A (the current functions) */
    PANEL_H_RANGE        /* the range, read-only */
} panel_hook_t;

#define PANEL_ANY   0xffu        /* a page every function gets */
#define PANEL_RAIL_ROWS 4       /* a rail page: F1..F4, and F5 goes back */
#define PANEL_NONE  0xffu        /* no such page */
#define PANEL_NSLOT 8             /* settings a function may have */
#define PANEL_STACK 3             /* how deep the pages nest */
#define PANEL_MAXROWS 12          /* rows on the page at once */

/* The pages. Page 0 is unused, so a page id of 0 means "none". The table is
 * a pointer so that a test can offer pages of its own. */
extern const panel_page_t *panel_pages;
extern uint8_t panel_npages;

/* The page F5 opens for the function being measured: its own, or the common
 * one, or none (PANEL_NONE) when the board cannot offer it. */
uint8_t panel_page_for(const struct app *a);

/* How the open page is shown (a panel_view_t). */
uint8_t panel_view(const struct app *a);

/* The rail: the label and the value of the row on soft key i (0..3), and
 * whether there is one. A rail page puts its rows in the softkeys and
 * leaves the measurement on screen. */
bool panel_rail_row(const struct app *a, int i, const char **label, char *value, size_t cap);
/* The soft key under the cursor (a rail page), 0..3. */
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

/* The modal picker: the choices it offers (the row's names) and the one
 * under the cursor. */
int panel_pick_count(const struct app *a);
const char *panel_pick_name(const struct app *a, int i);

#endif
