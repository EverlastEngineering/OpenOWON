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

/* The current functions' page: the jack to measure on. The A-jack ranges are
 * the ones from READOUT_CURRENT_A_FIRST up (readout.h).
 *
 * A rail page: the rows go in the softkeys and the reading stays on screen.
 * Three of the four softkeys are empty for now: SPEED, BEEPER and THEME are
 * the meter's own state, and a row that changes them needs a hook of its
 * own (docs/ui-panel-framework.md, the open questions). */
static const panel_row_t current_rows[] = {
    { "INPUT", NULL, PANEL_HOOK, PANEL_H_INPUT, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0 },
};

static const panel_page_t default_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE },        /* 0: unused */
    { "DC CURRENT", current_rows, 4, MEAS_DCI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
    { "AC CURRENT", current_rows, 4, MEAS_ACI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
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

static int nnames(const char *const *names)
{
    int n = 0;
    if (names) while (names[n]) n++;
    return n;
}

static int16_t slot_value(const app_t *a, const panel_row_t *row)
{
    return row->slot < PANEL_NSLOT ? a->pset[a->fn][row->slot] : 0;
}

static void hook_value(const app_t *a, uint8_t hook, char *out, size_t cap)
{
    switch (hook) {
    case PANEL_H_INPUT:
        snprintf(out, cap, "%s", a->range[a->fn] >= READOUT_CURRENT_A_FIRST ? "A" : "mA");
        break;
    case PANEL_H_RANGE: {
        char rl[20];
        readout_range_label(rl, sizeof rl, a->fn, a->range[a->fn]);
        snprintf(out, cap, "%s", rl);
        break;
    }
    default:
        out[0] = 0;
        break;
    }
}

/* A row's value, as it is shown. */
static void panel_value(const app_t *a, const panel_row_t *row, char *out, size_t cap)
{
    int16_t v = slot_value(a, row);
    int n = nnames(row->names);
    out[0] = 0;
    switch (row->kind) {
    case PANEL_BOOL: snprintf(out, cap, "%s", v ? "ON" : "OFF"); break;
    case PANEL_ENUM:
    case PANEL_PICK:
        if (row->names && v >= 0 && v < n) snprintf(out, cap, "%s", row->names[v]);
        break;
    case PANEL_NUM: snprintf(out, cap, "%d", (int)v); break;
    case PANEL_INFO: if (row->names) snprintf(out, cap, "%s", row->names[0]); break;
    case PANEL_HOOK: hook_value(a, row->slot, out, cap); break;
    case PANEL_PAGE: snprintf(out, cap, ">"); break;     /* opens a page */
    default: break;
    }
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

static void hook_adjust(struct app *a, uint8_t hook, int dir)
{
    (void)dir;                             /* a hook decides for itself */
    switch (hook) {
    case PANEL_H_INPUT:                    /* the jack: mA <-> A */
        if (!app_jack_avail(a)) break;
        a->range[a->fn] = a->range[a->fn] >= READOUT_CURRENT_A_FIRST ? READOUT_CURRENT_A_FIRST - 1
                                                                      : READOUT_CURRENT_A_FIRST;
        app_restart(a);
        break;
    default:
        break;
    }
}

static void panel_adjust(struct app *a, int dir)
{
    const panel_page_t *pg = current_page(a);
    if (!pg || a->panel_sel >= pg->nrows) return;
    const panel_row_t *row = &pg->rows[a->panel_sel];
    int16_t v = slot_value(a, row);
    switch (row->kind) {
    case PANEL_BOOL:
        a->pset[a->fn][row->slot] = !v;
        break;
    case PANEL_ENUM: {
        int n = nnames(row->names);
        int nv = v + dir;
        if (nv < 0) nv = 0;
        if (n && nv >= n) nv = n - 1;
        a->pset[a->fn][row->slot] = (int16_t)nv;
        break;
    }
    case PANEL_PICK:                      /* opens the modal picker */
        if (dir > 0) {
            a->panel_pick = (uint8_t)(a->panel_sel + 1);
        }
        break;
    case PANEL_NUM: {
        int nv = v + dir * (row->step ? row->step : 1);
        if (nv < row->min) nv = row->min;
        if (nv > row->max) nv = row->max;
        a->pset[a->fn][row->slot] = (int16_t)nv;
        break;
    }
    case PANEL_PAGE:
        if (dir > 0) panel_push(a, row->page);
        break;
    case PANEL_HOOK:
        hook_adjust(a, row->slot, dir);
        break;
    default:
        break;
    }
    a->dirty = true;
}

/* The picker: the choices of the row that opened it. */
int panel_pick_count(const app_t *a)
{
    const panel_page_t *pg = current_page(a);
    if (!a->panel_pick || !pg || a->panel_pick - 1 >= pg->nrows) return 0;
    return nnames(pg->rows[a->panel_pick - 1].names);
}

const char *panel_pick_name(const app_t *a, int i)
{
    const panel_page_t *pg = current_page(a);
    if (!a->panel_pick || !pg || a->panel_pick - 1 >= pg->nrows) return "";
    const char *const *names = pg->rows[a->panel_pick - 1].names;
    if (!names || i < 0 || i >= nnames(names)) return "";
    return names[i];
}

/* Keys while a panel is open. F1/F2 pick a row, F3/F4 change it, F5 goes
 * back; any other key closes the panel and does its usual job.
 *
 * A rail page is different: the softkeys *are* the rows, so F1..F4 act on
 * their own row, and the arrows are the cursor (LEFT/RIGHT change the row
 * under it). The Buzz submenu did this by hand (docs/ui-panel-framework.md). */
bool panel_key(struct app *a, app_key_t k)
{
    a->dirty = true;
    if (panel_view(a) == PANEL_VIEW_RAIL && !a->panel_pick) {
        const panel_page_t *pg = current_page(a);
        switch (k) {
        case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4:
            if (!pg) return true;
            a->panel_sel = (uint8_t)(k - KEY_F1);
            panel_adjust(a, +1);
            return true;
        case KEY_F5:
            panel_back(a);
            return true;
        case KEY_UP:
            if (pg && pg->nrows) {
                int n = pg->nrows < PANEL_RAIL_ROWS ? pg->nrows : PANEL_RAIL_ROWS;
                a->panel_sel = (uint8_t)((a->panel_sel + n - 1) % n);
            }
            return true;
        case KEY_DOWN:
            if (pg && pg->nrows) {
                int n = pg->nrows < PANEL_RAIL_ROWS ? pg->nrows : PANEL_RAIL_ROWS;
                a->panel_sel = (uint8_t)((a->panel_sel + 1) % n);
            }
            return true;
        case KEY_RIGHT: panel_adjust(a, +1); return true;
        case KEY_LEFT:  panel_adjust(a, -1); return true;
        default:
            panel_close(a);
            return false;                 /* leave and do its job */
        }
    }
    if (a->panel_pick) {                  /* the modal picker has the keys */
        const panel_page_t *pg = current_page(a);
        int n = panel_pick_count(a);
        int16_t *v = &a->pset[a->fn][pg->rows[a->panel_pick - 1].slot];
        switch (k) {
        case KEY_UP: case KEY_F1:
            if (n > 1) *v = (int16_t)((*v + n - 1) % n);
            return true;
        case KEY_DOWN: case KEY_F2:
            if (n > 1) *v = (int16_t)((*v + 1) % n);
            return true;
        case KEY_RIGHT: case KEY_F3: return true;    /* chosen already */
        case KEY_LEFT: case KEY_F4: return true;
        case KEY_F5: panel_back(a); return true;
        default: panel_close(a); return false;
        }
    }
    switch (k) {
    case KEY_UP: case KEY_F1:   panel_move(a, -1); return true;
    case KEY_DOWN: case KEY_F2: panel_move(a, +1); return true;
    case KEY_RIGHT: case KEY_F3: panel_adjust(a, +1); return true;
    case KEY_LEFT: case KEY_F4:  panel_adjust(a, -1); return true;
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
    if (a->panel_pick) {                  /* the modal over the page */
        int n2 = panel_pick_count(a);
        const char *names[PANEL_MAXROWS];
        for (int i = 0; i < n2 && i < PANEL_MAXROWS; i++) names[i] = panel_pick_name(a, i);
        screen_modal_pick(f, th, pg->title, names, n2 > PANEL_MAXROWS ? PANEL_MAXROWS : n2,
                          a->pset[a->fn][pg->rows[a->panel_pick - 1].slot]);
    }
}
