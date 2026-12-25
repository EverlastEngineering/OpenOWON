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
typedef struct { const char *name; int32_t value; } panel_choice_t;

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
    int32_t min, max;           /* PANEL_NUM: the range */
    int32_t step;               /* PANEL_NUM: the step per press */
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

/* A page: a list of rows with a title. `owner` is the set of functions the
 * page belongs to (a mask, so one page can serve several screens); a linked
 * page is not offered by F5 on its own, it is opened by a row. */
typedef struct {
    const char *title;
    const panel_row_t *rows;
    uint8_t nrows;
    uint16_t owner;            /* a mask of functions; PANEL_ANY is every one */
    uint8_t need;              /* a panel_need_t */
    uint8_t view;              /* a panel_view_t */
    bool linked;               /* opened by a row, not by F5 */
} panel_page_t;

/* The rows whose value is the meter's own, not a setting. A hook says what
 * its choices are and knows how to set itself, so the engine can show it,
 * step it and put it in the modal without knowing what it is. Each hook
 * costs a little code, so keep them few. */
typedef enum {
    PANEL_H_NONE = 0,
    PANEL_H_INPUT,       /* the jack: mA or A (the current functions) */
    PANEL_H_RANGE,       /* the range, read-only */
    PANEL_H_BUZZ_ARMED,  /* the Buzz alarm: on or off */
    PANEL_H_BUZZ_TH,     /* the Buzz threshold, in the screen's base unit */
    PANEL_H_BUZZ_STEP,   /* the Buzz increment: an index into the ladder */
    PANEL_H_BUZZ_SIGN,   /* the Buzz sign: the positive one, or either */
    PANEL_H_BUZZ_PWR,    /* the armed state survives a power cycle */
    PANEL_H_SPEED,       /* the conversion speed */
    PANEL_H_BEEPER,      /* the beeper, on or off */
    PANEL_H_DBM_REF,     /* the dBm reference impedance */
    PANEL_H_THEME        /* the theme */
} panel_hook_t;

/* A hook's choices and its value. */
const panel_choice_t *panel_hook_choices(const struct app *a, uint8_t hook);
int32_t panel_hook_value(const struct app *a, uint8_t hook);
void panel_hook_set(struct app *a, uint8_t hook, int32_t value);
/* How much a press moves a hook's value by (it may be its own step). */
int32_t panel_hook_step(const struct app *a, uint8_t hook);
/* How a hook's value reads ("12mV", "mA"): it may not be a plain number. */
void panel_hook_text(const struct app *a, uint8_t hook, char *out, size_t cap);

/* The pages that ship, by id. The table is a pointer, so a test can offer
 * pages of its own, but the ids below are the ones the rows refer to. */
enum {
    PANEL_PAGE_NONE = 0,
    PANEL_PAGE_DCI = 1,        /* the current functions: the input */
    PANEL_PAGE_ACI = 2,
    PANEL_PAGE_MAIN = 3,       /* what every screen's rail offers */
    PANEL_PAGE_ALARM = 4,      /* the Buzz alarm's own rows */
    PANEL_PAGE_SETTINGS = 5    /* the second level: the meter's own settings */
};

#define PANEL_ANY   0xffffu      /* a page every function gets */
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
