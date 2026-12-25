/* The panel framework. See panel.h for what it is for. */
#include "panel.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "readout.h"
#include "ui.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

/* ---- the hooks ------------------------------------------------------------- */

/* The jack the current functions measure on. */
static const panel_choice_t input_choices[] = {
    { "mA", 0 }, { "A", 1 }, { NULL, 0 }
};

const panel_choice_t *panel_hook_choices(uint8_t hook)
{
    switch (hook) {
    case PANEL_H_INPUT: return input_choices;
    default: return NULL;
    }
}

int16_t panel_hook_value(const app_t *a, uint8_t hook)
{
    switch (hook) {
    case PANEL_H_INPUT:
        return a->range[a->fn] >= READOUT_CURRENT_A_FIRST ? 1 : 0;
    case PANEL_H_RANGE:
        return (int16_t)a->range[a->fn];
    default:
        return 0;
    }
}

void panel_hook_set(app_t *a, uint8_t hook, int16_t value)
{
    switch (hook) {
    case PANEL_H_INPUT:                    /* the jack: mA <-> A */
        if (!app_jack_avail(a)) break;
        if (value == panel_hook_value(a, hook)) break;
        a->range[a->fn] = value ? READOUT_CURRENT_A_FIRST : READOUT_CURRENT_A_FIRST - 1;
        app_restart(a);
        break;
    default:
        break;
    }
}

/* ---- the pages ------------------------------------------------------------- */

/* The current functions' page: the jack to measure on. The A-jack ranges are
 * the ones from READOUT_CURRENT_A_FIRST up (readout.h).
 *
 * A rail page: the rows go in the softkeys and the reading stays on screen.
 * Three of the rows are empty for now: SPEED, BEEPER and THEME are the
 * meter's own state, and a row that changes them needs a hook of its own
 * (docs/ui-panel-framework.md, the open questions). */
static const panel_row_t current_rows[] = {
    { "INPUT", NULL, PANEL_HOOK, PANEL_H_INPUT, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0 },
};

static const panel_page_t default_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE },        /* 0: unused */
    { "DC CURRENT", current_rows, 5, MEAS_DCI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
    { "AC CURRENT", current_rows, 5, MEAS_ACI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
};
const panel_page_t *panel_pages = default_pages;
uint8_t panel_npages = (uint8_t)(sizeof(default_pages) / sizeof(default_pages[0]));

/* ---- the pages ------------------------------------------------------------- */

static const panel_page_t *page_by_id(uint8_t id)
{
    return id < panel_npages ? &panel_pages[id] : NULL;
}

static const panel_page_t *current_page(const app_t *a)
{
    return a->panel_level ? page_by_id(a->panel_stack[a->panel_level - 1]) : NULL;
}

/* The row under the cursor (a full page). */
static const panel_row_t *current_row(const app_t *a)
{
    const panel_page_t *pg = current_page(a);
    if (!pg || a->panel_sel >= pg->nrows) return NULL;
    return &pg->rows[a->panel_sel];
}

/* What the board must have for a page to make sense (a page of choices the
 * meter cannot offer is no page at all). */
static bool page_available(const app_t *a, const panel_page_t *pg)
{
    switch (pg->need) {
    case PANEL_NEED_AJACK: return app_jack_avail(a);
    default: return true;
    }
}

uint8_t panel_view(const app_t *a)
{
    const panel_page_t *pg = current_page(a);
    return pg ? pg->view : PANEL_VIEW_FULL;
}

uint8_t panel_page_for(const app_t *a)
{
    uint8_t fn = (uint8_t)a->fn;
    uint8_t any = PANEL_NONE;
    for (uint8_t i = 1; i < panel_npages; i++) {
        const panel_page_t *pg = &panel_pages[i];
        if (pg->owner == fn) return page_available(a, pg) ? i : PANEL_NONE;
        if (pg->owner == PANEL_ANY && any == PANEL_NONE) any = i;
    }
    return any;                        /* the common page, or none */
}

/* ---- the rows -------------------------------------------------------------- */

static int nchoices(const panel_choice_t *c)
{
    int n = 0;
    if (c) while (c[n].name) n++;
    return n;
}

/* A row's choices: its own, or a hook's. */
static const panel_choice_t *row_choices(const panel_row_t *row)
{
    return row->kind == PANEL_HOOK ? panel_hook_choices(row->slot) : row->choices;
}

static int16_t row_value(const app_t *a, const panel_row_t *row)
{
    if (row->kind == PANEL_HOOK) return panel_hook_value(a, row->slot);
    return row->slot < PANEL_NSLOT ? a->pset[a->fn][row->slot] : 0;
}

static void row_set(app_t *a, const panel_row_t *row, int16_t v)
{
    if (row->kind == PANEL_HOOK) panel_hook_set(a, row->slot, v);
    else if (row->slot < PANEL_NSLOT) a->pset[a->fn][row->slot] = v;
}

/* The name of the choice a value stands for. */
static const char *choice_name(const panel_choice_t *c, int16_t v)
{
    if (c) for (int i = 0; c[i].name; i++) if (c[i].value == v) return c[i].name;
    return NULL;
}

/* A row's value, as it is shown. */
static void panel_value(const app_t *a, const panel_row_t *row, char *out, size_t cap)
{
    int16_t v = row_value(a, row);
    const panel_choice_t *c = row_choices(row);
    const char *nm = choice_name(c, v);
    out[0] = 0;
    switch (row->kind) {
    case PANEL_CHOICE:
    case PANEL_NUM:
    case PANEL_HOOK:
        if (nm) snprintf(out, cap, "%s", nm);
        else snprintf(out, cap, "%d", (int)v);
        break;
    case PANEL_INFO:
        if (row->choices && row->choices[0].name) snprintf(out, cap, "%s", row->choices[0].name);
        break;
    case PANEL_PAGE: snprintf(out, cap, ">"); break;     /* opens a page */
    default: break;
    }
}

/* ---- the panel ------------------------------------------------------------- */

bool panel_open(struct app *a, uint8_t page)
{
    if (page == PANEL_NONE || page >= panel_npages) return false;
    a->panel_level = 1;
    a->panel_stack[0] = page;
    a->panel_sel = 0;
    a->panel_pick = 0;
    a->dirty = true;
    return true;
}

void panel_close(struct app *a)
{
    a->panel_level = 0;
    a->panel_pick = 0;
    a->dirty = true;
}

/* A row that opens another page: the second level, and the third under it. */
static void panel_push(struct app *a, uint8_t page)
{
    if (page == PANEL_NONE || page >= panel_npages) return;
    if (a->panel_level >= PANEL_STACK) return;
    a->panel_stack[a->panel_level++] = page;
    a->panel_sel = 0;
    a->panel_pick = 0;
    a->dirty = true;
}

/* F5: back a level, and out at the first one. */
static void panel_back(struct app *a)
{
    if (a->panel_pick) {                   /* the picker closes first */
        a->panel_pick = 0;
        a->dirty = true;
        return;
    }
    if (a->panel_level > 1) {
        a->panel_level--;
        a->panel_sel = 0;
    } else {
        panel_close(a);
    }
}

static void panel_move(struct app *a, int dir)
{
    const panel_page_t *pg = current_page(a);
    int n = pg ? pg->nrows : 0;
    if (n < 1) return;
    a->panel_sel = (uint8_t)((a->panel_sel + n + dir) % n);
    a->dirty = true;
}

/* Step a row's value by dir. A choice row steps through its list; a number
 * row by its step; a hook sets itself. */
static void panel_step(app_t *a, const panel_row_t *row, int dir)
{
    if (!row) return;
    const panel_choice_t *c = row_choices(row);
    int n = nchoices(c);
    int16_t v = row_value(a, row);
    switch (row->kind) {
    case PANEL_CHOICE:
    case PANEL_HOOK: {
        if (n < 1) break;
        int idx = 0;
        for (int i = 0; i < n; i++) if (c[i].value == v) { idx = i; break; }
        idx += dir;
        if (idx < 0) idx = n - 1;                /* a list wraps round */
        if (idx >= n) idx = 0;
        row_set(a, row, c[idx].value);
        break;
    }
    case PANEL_NUM: {
        int nv = v + dir * (row->step ? row->step : 1);
        if (nv < row->min) nv = row->min;
        if (nv > row->max) nv = row->max;
        row_set(a, row, (int16_t)nv);
        break;
    }
    case PANEL_PAGE:
        if (dir > 0) panel_push(a, row->page);
        break;
    case PANEL_BACK:
        if (dir > 0) panel_back(a);
        break;
    case PANEL_EXIT:
        if (dir > 0) panel_close(a);
        break;
    default:
        break;
    }
    a->dirty = true;
}

/* The picker: the choices of the row that opened it. */
static const panel_row_t *pick_row(const app_t *a)
{
    const panel_page_t *pg = current_page(a);
    if (!a->panel_pick || !pg || a->panel_pick - 1 >= pg->nrows) return NULL;
    return &pg->rows[a->panel_pick - 1];
}

int panel_pick_count(const app_t *a)
{
    const panel_row_t *row = pick_row(a);
    return row ? nchoices(row_choices(row)) : 0;
}

const char *panel_pick_name(const app_t *a, int i)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return "";
    const panel_choice_t *c = row_choices(row);
    if (!c || i < 0 || i >= nchoices(c)) return "";
    return c[i].name;
}

/* The choice under the cursor in the picker, and the one it stands for. */
static int pick_index(const app_t *a)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return 0;
    const panel_choice_t *c = row_choices(row);
    int n = nchoices(c);
    int16_t v = row_value(a, row);
    for (int i = 0; i < n; i++) if (c[i].value == v) return i;
    return 0;
}

/* The picker moves the value itself, so the effect is seen at once. */
static void pick_move(app_t *a, int dir)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return;
    const panel_choice_t *c = row_choices(row);
    int n = nchoices(c);
    if (n < 1) return;
    int idx = pick_index(a) + dir;
    if (idx < 0) idx = n - 1;                    /* it wraps round */
    if (idx >= n) idx = 0;
    row_set(a, row, c[idx].value);
    a->dirty = true;
}

/* The modal closes: the highlighted choice is the value already, so this
 * is "take it". */
static void pick_close(app_t *a)
{
    a->panel_pick = 0;
    a->dirty = true;
}

/* The rail: the row on soft key i. An empty row has no label and does
 * nothing (the softkey is drawn blank). */
bool panel_rail_row(const app_t *a, int i, const char **label, char *value, size_t cap)
{
    const panel_page_t *pg = current_page(a);
    if (label) *label = NULL;
    if (value && cap) value[0] = 0;
    if (!pg || pg->view != PANEL_VIEW_RAIL) return false;
    if (i < 0 || i >= pg->nrows || i >= PANEL_RAIL_ROWS) return false;
    const panel_row_t *row = &pg->rows[i];
    if (!row->label || !row->label[0]) return false;      /* an empty button */
    if (label) *label = row->label;
    if (value && cap) panel_value(a, row, value, cap);
    return true;
}

int panel_rail_cursor(const app_t *a)
{
    int c = a->panel_sel;
    if (c < 0 || c >= PANEL_RAIL_ROWS) c = 0;
    return c;
}

/* Keys while a panel is open.
 *
 * A rail page is different: the softkeys *are* the rows, so F1..F5 act on
 * their own row, and the arrows are the cursor (LEFT/RIGHT change the row
 * under it). The Buzz submenu did this by hand (docs/ui-panel-framework.md).
 *
 * A row with choices opens the modal when its own key is pressed; the
 * arrows step it without the modal.
 */
bool panel_key(struct app *a, app_key_t k)
{
    a->dirty = true;
    if (a->panel_pick) {
        /* The modal picker: the key that opened it cycles the choices (press
         * it again and it moves on), the arrows cycle them too, and the
         * Range key (KEY_LEFT) takes the highlighted one and closes. */
        switch (k) {
        case KEY_UP:   pick_move(a, -1); return true;
        case KEY_DOWN: case KEY_RIGHT: pick_move(a, +1); return true;
        case KEY_LEFT: pick_close(a); return true;     /* OK: take it */
        case KEY_F5:   pick_close(a); return true;     /* and close */
        case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4:
            pick_move(a, +1); return true;             /* cycle on */
        default: panel_close(a); return false;
        }
    }
    const panel_page_t *pg = current_page(a);
    if (pg && pg->view == PANEL_VIEW_RAIL) {
        switch (k) {
        case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4: case KEY_F5: {
            int i = k - KEY_F1;
            if (i >= pg->nrows) return true;
            const panel_row_t *row = &pg->rows[i];
            if (!row->label || !row->label[0]) return true;     /* an empty key */
            a->panel_sel = (uint8_t)i;
            if (nchoices(row_choices(row)) > 1) {
                a->panel_pick = (uint8_t)(i + 1);                /* the modal */
                a->panel_owner = k;                              /* it cycles the choices */
            } else {
                panel_step(a, row, +1);
            }
            return true;
        }
        case KEY_UP: case KEY_DOWN:
            /* The softkeys are the way into a rail: the arrows do nothing
             * here, so a row is only ever chosen by its own key. */
            return true;
        case KEY_RIGHT: case KEY_LEFT: {
            const panel_row_t *row = current_row(a);
            panel_step(a, row, k == KEY_RIGHT ? +1 : -1);
            return true;
        }
        default:
            panel_close(a);
            return false;                 /* leave and do its job */
        }
    }
    switch (k) {
    case KEY_UP: case KEY_F1:   panel_move(a, -1); return true;
    case KEY_DOWN: case KEY_F2: panel_move(a, +1); return true;
    case KEY_RIGHT: case KEY_F3: {
        /* A row with choices opens the modal (the whole list at once); a row
         * without them steps. LEFT always steps back one. */
        const panel_row_t *row = current_row(a);
        if (row && nchoices(row_choices(row)) > 1 && !a->panel_pick) {
            a->panel_pick = (uint8_t)(a->panel_sel + 1);
            a->panel_owner = k;                                  /* it cycles the choices */
            a->dirty = true;
            return true;
        }
        panel_step(a, row, +1);
        return true;
    }
    case KEY_LEFT: case KEY_F4:  panel_step(a, current_row(a), -1); return true;
    case KEY_F5: panel_back(a); return true;
    default: panel_close(a); return false;         /* leave and do its job */
    }
}

/* ---- drawing --------------------------------------------------------------- */

void panel_draw(const app_t *a, fb_t *f, const theme_t *th, const softkey_t *keys, int nkeys)
{
    const panel_page_t *pg = current_page(a);
    if (!pg) return;
    int rows = screen_menu_rows();
    int n = pg->nrows;
    int sel = a->panel_sel < n ? a->panel_sel : 0;
    int first = sel - rows / 2;
    if (first > n - rows) first = n - rows;
    if (first < 0) first = 0;
    int m = n - first < rows ? n - first : rows;
    if (m > PANEL_MAXROWS) m = PANEL_MAXROWS;
    const char *lp[PANEL_MAXROWS], *vp[PANEL_MAXROWS];
    char val[PANEL_MAXROWS][16];
    for (int i = 0; i < m; i++) {
        lp[i] = pg->rows[first + i].label;
        panel_value(a, &pg->rows[first + i], val[i], sizeof val[i]);
        vp[i] = val[i];
    }
    screen_menu_ex(f, th, pg->title, lp, vp, m, sel - first, keys, nkeys, NULL);
    panel_draw_picker(a, f, th);
}

/* The modal over whatever is on screen: the page, or the measurement (a rail
 * page keeps the measurement, and the modal sits over it). */
void panel_draw_picker(const app_t *a, fb_t *f, const theme_t *th)
{
    if (!a->panel_pick) return;
    const panel_page_t *pg = current_page(a);
    int n2 = panel_pick_count(a);
    const char *names[PANEL_MAXROWS];
    for (int i = 0; i < n2 && i < PANEL_MAXROWS; i++) names[i] = panel_pick_name(a, i);
    const panel_row_t *row = pick_row(a);
    screen_modal_pick(f, th, row && row->label ? row->label : (pg ? pg->title : ""), names,
                      n2 > PANEL_MAXROWS ? PANEL_MAXROWS : n2, pick_index(a));
}
