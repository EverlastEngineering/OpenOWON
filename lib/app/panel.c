/* The panel framework. See panel.h for what it is for. */
#include "panel.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buzz.h"
#include "readout.h"
#include "sound.h"
#include "ui.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

/* The name of the choice a value stands for. */
static const char *choice_name(const panel_choice_t *c, int32_t v)
{
    if (c) for (int i = 0; c[i].name; i++) if (c[i].value == v) return c[i].name;
    return NULL;
}

/* ---- the hooks ------------------------------------------------------------- */

/* The jack the current functions measure on. */
static const panel_choice_t input_choices[] = {
    { "mA", 0 }, { "A", 1 }, { NULL, 0 }
};

/* The Buzz's increment ladder: the decades of the screen's base unit. Its
 * names are made up as the screen is asked for them, so they are the same
 * text the threshold reads. */
static panel_choice_t buzz_step_choices[BUZZ_DECADES + 1];
static char buzz_step_names[BUZZ_DECADES][16];

/* The Buzz's threshold: the ladder's decades, the screen's ceiling, and the
 * threshold as it is now, so the modal always shows where the value is
 * (the default is not on the ladder). */
static panel_choice_t buzz_th_choices[BUZZ_DECADES + 2];
static char buzz_th_names[BUZZ_DECADES + 2][16];

/* The ladder's decades, as counts of the screen's base unit. */
static int32_t decade(int idx)
{
    int32_t v = 1;
    for (int i = 0; i < idx; i++) v *= 10;
    return v;
}

/* The speeds, in the order the F5 shortcut steps them (issue #70): ULO,
 * VLO, LOW, MID, HIGH, so the modal cycles the way the shortcut did. */
static const panel_choice_t speed_choices[] = {
    { "ULO", APP_SPEED_ULO }, { "VLO", APP_SPEED_VLO }, { "LOW", APP_SPEED_LOW },
    { "MID", APP_SPEED_MID }, { "HIGH", APP_SPEED_HIGH }, { NULL, 0 }
};
static const panel_choice_t onoff_choices[] = {
    { "OFF", 0 }, { "ON", 1 }, { NULL, 0 }
};

/* The themes (app_themes). Their names are the themes' own. */
static panel_choice_t theme_choices[APP_NTHEMES + 1];

/* The dBm reference impedances (meas_dbm_rref). Their names are made up as
 * they are asked for, so they are the text the menu shows. */
static panel_choice_t rref_choices[MEAS_NRREF + 1];
static char rref_names[MEAS_NRREF][12];

/* The alarm's sign: the positive one only, or either sign. */
static const panel_choice_t buzz_sign_choices[] = {
    { "+", 0 }, { "\xC2\xB1", 1 }, { NULL, 0 }
};

/* The threshold's list: the ladder, the ceiling and the value as it is
 * now, in order. The names are the threshold's own text, so the modal and
 * the softkey say the same thing. */
static const panel_choice_t *buzz_threshold_list(const app_t *a)
{
    int i = buzz_index(a);
    if (i < 0) return NULL;
    const buzz_screen_t *sc = &buzz_screens[i];
    int32_t vals[BUZZ_DECADES + 2];
    int n = 0;
    for (int k = 0; k < sc->steps && k < BUZZ_DECADES; k++) vals[n++] = decade(k);
    vals[n++] = sc->ceiling;                  /* the screen's top range */
    int32_t cur = a->buzz_th[i];
    if (cur > 0) {
        int have = 0;
        for (int k = 0; k < n; k++) if (vals[k] == cur) have = 1;
        if (!have) {                          /* the value as it is now */
            int at = n;
            for (int k = 0; k < n; k++) if (vals[k] > cur) { at = k; break; }
            for (int k = n; k > at; k--) vals[k] = vals[k - 1];
            vals[at] = cur;
            n++;
        }
    }
    for (int k = 0; k < n; k++) {
        buzz_count_text(a, vals[k], buzz_th_names[k], sizeof buzz_th_names[k]);
        buzz_th_choices[k].name = buzz_th_names[k];
        buzz_th_choices[k].value = vals[k];
    }
    buzz_th_choices[n].name = NULL;
    return buzz_th_choices;
}

const panel_choice_t *panel_hook_choices(const app_t *a, uint8_t hook)
{
    switch (hook) {
    case PANEL_H_INPUT: return input_choices;
    case PANEL_H_BEEPER: return onoff_choices;
    case PANEL_H_SPEED: return speed_choices;
    case PANEL_H_BUZZ_ARMED: return onoff_choices;
    case PANEL_H_BUZZ_PWR: return onoff_choices;
    case PANEL_H_BUZZ_SIGN: return buzz_bipolar(a) ? buzz_sign_choices : NULL;
    case PANEL_H_THEME: {
        for (int i = 0; i < APP_NTHEMES; i++) {
            theme_choices[i].name = app_themes[i]->name;
            theme_choices[i].value = i;
        }
        theme_choices[APP_NTHEMES].name = NULL;
        return theme_choices;
    }
    case PANEL_H_DBM_REF: {
        for (int i = 0; i < MEAS_NRREF; i++) {
            snprintf(rref_names[i], sizeof rref_names[i], "%u\xCE\xA9", meas_dbm_rref[i]);
            rref_choices[i].name = rref_names[i];
            rref_choices[i].value = i;
        }
        rref_choices[MEAS_NRREF].name = NULL;
        return rref_choices;
    }
    case PANEL_H_BUZZ_TH: return buzz_threshold_list(a);
    case PANEL_H_BUZZ_STEP: {
        int sc = buzz_index(a);
        const buzz_screen_t *s = buzz_screen(sc);
        if (!s) return NULL;
        for (int i = 0; i < s->steps && i < BUZZ_DECADES; i++) {
            buzz_step_text_at(a, sc, i, buzz_step_names[i], sizeof buzz_step_names[i]);
            buzz_step_choices[i].name = buzz_step_names[i];
            buzz_step_choices[i].value = i;
        }
        buzz_step_choices[s->steps].name = NULL;
        return buzz_step_choices;
    }
    default: return NULL;
    }
}

int32_t panel_hook_value(const app_t *a, uint8_t hook)
{
    switch (hook) {
    case PANEL_H_INPUT:
        return a->range[a->fn] >= READOUT_CURRENT_A_FIRST ? 1 : 0;
    case PANEL_H_RANGE:
        return a->range[a->fn];
    case PANEL_H_BUZZ_ARMED: return buzz_armed(a) ? 1 : 0;
    case PANEL_H_BUZZ_TH: return buzz_threshold(a);
    case PANEL_H_BUZZ_STEP: return buzz_step_index(a);
    case PANEL_H_BUZZ_SIGN: return buzz_either_sign(a) ? 1 : 0;
    case PANEL_H_BUZZ_PWR: return a->buzz_powerup ? 1 : 0;
    case PANEL_H_SPEED: return a->rate;
    case PANEL_H_BEEPER: return a->beeper ? 1 : 0;
    case PANEL_H_DBM_REF: return a->rref_idx;
    case PANEL_H_THEME: return a->theme_idx;
    default:
        return 0;
    }
}

void panel_hook_set(app_t *a, uint8_t hook, int32_t value)
{
    switch (hook) {
    case PANEL_H_INPUT:                    /* the jack: mA <-> A */
        if (!app_jack_avail(a)) break;
        if (value == panel_hook_value(a, hook)) break;
        a->range[a->fn] = value ? READOUT_CURRENT_A_FIRST : READOUT_CURRENT_A_FIRST - 1;
        app_restart(a);
        break;
    case PANEL_H_BUZZ_ARMED: buzz_set_armed(a, value != 0); break;
    case PANEL_H_BUZZ_TH: buzz_set_threshold(a, value); break;
    case PANEL_H_BUZZ_STEP: buzz_set_step_index(a, (int)value); break;
    case PANEL_H_BUZZ_SIGN: buzz_set_either_sign(a, value != 0); break;
    case PANEL_H_BUZZ_PWR: a->buzz_powerup = (value != 0); break;
    case PANEL_H_SPEED:
        if (value < 0 || value >= APP_NSPEED) break;
        a->rate = (uint8_t)value;
        app_apply_prefs(a);
        break;
    case PANEL_H_BEEPER: a->beeper = value != 0; break;
    case PANEL_H_DBM_REF:
        if (value < 0 || value >= MEAS_NRREF) break;
        if (value == a->rref_idx) break;
        a->rref_idx = (uint8_t)value;
        app_graph_reset(a);                   /* the dBm figures move */
        break;
    case PANEL_H_THEME:
        a->theme_idx = (int)((uint32_t)value % APP_NTHEMES);
        app_apply_prefs(a);                  /* the theme itself */
        break;
    default:
        break;
    }
}

/* How much a press moves a hook's value by. */
int32_t panel_hook_step(const app_t *a, uint8_t hook)
{
    switch (hook) {
    case PANEL_H_BUZZ_TH: return buzz_step_value(a);   /* the ladder's decade */
    default: return 1;
    }
}

/* How a hook's value reads: not every value is a plain number. */
void panel_hook_text(const app_t *a, uint8_t hook, char *out, size_t cap)
{
    out[0] = 0;
    switch (hook) {
    case PANEL_H_INPUT: {                        /* the jack */
        const char *nm = choice_name(panel_hook_choices(a, hook), panel_hook_value(a, hook));
        snprintf(out, cap, "%s", nm ? nm : "");
        break;
    }
    case PANEL_H_BUZZ_TH: buzz_threshold_text(a, out, cap); break;
    case PANEL_H_BUZZ_ARMED: snprintf(out, cap, "%s", buzz_armed(a) ? "ON" : "OFF"); break;
    case PANEL_H_BUZZ_SIGN: snprintf(out, cap, "%s", buzz_either_sign(a) ? "\xC2\xB1" : "+"); break;
    case PANEL_H_BUZZ_PWR:  snprintf(out, cap, "%s", a->buzz_powerup ? "ON" : "OFF"); break;
    case PANEL_H_BUZZ_STEP: {
        char b[16];
        buzz_step_text(a, buzz_step_index(a), b, sizeof b);
        snprintf(out, cap, "%s", b);
        break;
    }
    case PANEL_H_SPEED: snprintf(out, cap, "%s", app_speed_name[a->rate % APP_NSPEED]); break;
    case PANEL_H_BEEPER: snprintf(out, cap, "%s", a->beeper ? "ON" : "OFF"); break;
    case PANEL_H_DBM_REF: snprintf(out, cap, "%u\xCE\xA9", meas_dbm_rref[a->rref_idx % MEAS_NRREF]); break;
    case PANEL_H_THEME: snprintf(out, cap, "%s", a->theme->name); break;
    default: break;
    }
}

/* ---- the pages ------------------------------------------------------------- */

/* What every screen's rail offers: the speed, the theme, the alarm, a way
 * out and the second level. A rail page: the rows go in the softkeys and
 * the reading stays on screen (docs/ui-panel-framework.md). */
static const panel_row_t main_rows[] = {
    { "SPEED", NULL, PANEL_HOOK, PANEL_H_SPEED, 0, 0, 0, 0 },
    { "THEME", NULL, PANEL_HOOK, PANEL_H_THEME, 0, 0, 0, 0 },
    { "BUZZ", NULL, PANEL_PAGE, 0, 0, 0, 0, PANEL_PAGE_ALARM },
    { "EXIT", NULL, PANEL_EXIT, 0, 0, 0, 0, 0 },
    { "MORE", NULL, PANEL_PAGE, 0, 0, 0, 0, PANEL_PAGE_SETTINGS },
};

/* The current functions' rail: the jack first, because it is the one that
 * matters there, then the same rows as everybody else. The A-jack ranges
 * are the ones from READOUT_CURRENT_A_FIRST up (readout.h). */
static const panel_row_t current_rows[] = {
    { "INPUT", NULL, PANEL_HOOK, PANEL_H_INPUT, 0, 0, 0, 0 },
    { "SPEED", NULL, PANEL_HOOK, PANEL_H_SPEED, 0, 0, 0, 0 },
    { "THEME", NULL, PANEL_HOOK, PANEL_H_THEME, 0, 0, 0, 0 },
    { "BUZZ", NULL, PANEL_PAGE, 0, 0, 0, 0, PANEL_PAGE_ALARM },
    { "MORE", NULL, PANEL_PAGE, 0, 0, 0, 0, PANEL_PAGE_SETTINGS },
};

/* The Buzz alarm's own rail (B64): the alarm, its threshold, the increment
 * and the sign. The reading stays on screen while the alarm is set up -
 * which is the point of it. */
static const panel_row_t alarm_rows[] = {
    { "BUZZ", NULL, PANEL_HOOK, PANEL_H_BUZZ_ARMED, 0, 0, 0, 0 },
    { "THRES", NULL, PANEL_HOOK, PANEL_H_BUZZ_TH, 0, 0, 0, 0 },
    { "STEP", NULL, PANEL_HOOK, PANEL_H_BUZZ_STEP, 0, 0, 0, 0 },
    { "SIGN", NULL, PANEL_HOOK, PANEL_H_BUZZ_SIGN, 0, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0 },
};

/* The second level: the meter's own settings, the ones that are not the
 * function's. It is linked: it is opened by the MORE row of the rail
 * below, not by F5 on the measurement screen. */
static const panel_row_t settings_rows[] = {
    { "BEEPER", NULL, PANEL_HOOK, PANEL_H_BEEPER, 0, 0, 0, 0 },
    { "AT PWR", NULL, PANEL_HOOK, PANEL_H_BUZZ_PWR, 0, 0, 0, 0 },
    { "dB REF", NULL, PANEL_HOOK, PANEL_H_DBM_REF, 0, 0, 0, 0 },
    { "EXIT", NULL, PANEL_EXIT, 0, 0, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0 },
};

#define PAGE_OF(fn) (1u << (fn))
/* The screens that have a rail of their own: everything but continuity and
 * diode (which have nothing to set) and the current functions (which have
 * the jack as their first row). */
#define PAGE_RAIL_FNS (PAGE_OF(MEAS_DCV) | PAGE_OF(MEAS_ACV) | PAGE_OF(MEAS_OHM2) | \
                       PAGE_OF(MEAS_OHM4) | PAGE_OF(MEAS_CAP) | PAGE_OF(MEAS_FREQ) | \
                       PAGE_OF(MEAS_TEMP))

static const panel_page_t default_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL, false },   /* 0: unused */
    { "DC CURRENT", current_rows, 5, PAGE_OF(MEAS_DCI), PANEL_NEED_AJACK, PANEL_VIEW_RAIL, false },
    { "AC CURRENT", current_rows, 5, PAGE_OF(MEAS_ACI), PANEL_NEED_AJACK, PANEL_VIEW_RAIL, false },
    { "MORE", main_rows, 5, PAGE_RAIL_FNS, PANEL_NEED_NONE, PANEL_VIEW_RAIL, false },
    { "BUZZ", alarm_rows, 5, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL, true },
    { "SETTINGS", settings_rows, 5, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL, true },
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
    uint16_t fn = 1u << (unsigned)a->fn;
    for (uint8_t i = 1; i < panel_npages; i++) {
        const panel_page_t *pg = &panel_pages[i];
        if (pg->linked) continue;        /* opened by a row, not by F5 */
        if (!(pg->owner & fn)) continue;
        return page_available(a, pg) ? i : PANEL_NONE;
    }
    return PANEL_NONE;                  /* no page: the screen keeps what it had */
}

/* ---- the rows -------------------------------------------------------------- */

static int nchoices(const panel_choice_t *c)
{
    int n = 0;
    if (c) while (c[n].name) n++;
    return n;
}

/* A row's choices: its own, or a hook's. */
static const panel_choice_t *row_choices(const app_t *a, const panel_row_t *row)
{
    return row->kind == PANEL_HOOK ? panel_hook_choices(a, row->slot) : row->choices;
}

static int32_t row_value(const app_t *a, const panel_row_t *row)
{
    if (row->kind == PANEL_HOOK) return panel_hook_value(a, row->slot);
    return row->slot < PANEL_NSLOT ? a->pset[a->fn][row->slot] : 0;
}

static void row_set(app_t *a, const panel_row_t *row, int32_t v)
{
    if (row->kind == PANEL_HOOK) panel_hook_set(a, row->slot, v);
    else if (row->slot < PANEL_NSLOT) a->pset[a->fn][row->slot] = v;
}

/* A row's value, as it is shown. */
static void panel_value(const app_t *a, const panel_row_t *row, char *out, size_t cap)
{
    int16_t v = row_value(a, row);
    const panel_choice_t *c = row_choices(a, row);
    const char *nm = choice_name(c, v);
    out[0] = 0;
    switch (row->kind) {
    case PANEL_HOOK:
        panel_hook_text(a, row->slot, out, cap);     /* it may not be a number */
        break;
    case PANEL_CHOICE:
    case PANEL_NUM:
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
    const panel_choice_t *c = row_choices(a, row);
    int n = nchoices(c);
    int32_t v = row_value(a, row);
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
        int32_t step = row->kind == PANEL_HOOK ? panel_hook_step(a, row->slot) : (row->step ? row->step : 1);
        int32_t nv = v + dir * step;
        if (row->max > row->min) {              /* the row has a range */
            if (nv < row->min) nv = row->min;
            if (nv > row->max) nv = row->max;
        }
        row_set(a, row, nv);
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
    return row ? nchoices(row_choices(a, row)) : 0;
}

const char *panel_pick_name(const app_t *a, int i)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return "";
    const panel_choice_t *c = row_choices(a, row);
    if (!c || i < 0 || i >= nchoices(c)) return "";
    return c[i].name;
}

/* The choice under the cursor in the picker, and the one it stands for. */
static int pick_index(const app_t *a)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return 0;
    const panel_choice_t *c = row_choices(a, row);
    int n = nchoices(c);
    int32_t v = row_value(a, row);
    for (int i = 0; i < n; i++) if (c[i].value == v) return i;
    return 0;
}

/* The picker moves the value itself, so the effect is seen at once. */
static void pick_move(app_t *a, int dir)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return;
    const panel_choice_t *c = row_choices(a, row);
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

/* A row the screen does not have: the sign row only means something on the
 * screens that can read negative. */
static bool row_hidden(const app_t *a, const panel_row_t *row)
{
    if (row->kind == PANEL_HOOK && row->slot == PANEL_H_BUZZ_SIGN)
        return !buzz_bipolar(a);
    return false;
}

/* The row on soft key i. The rail packs its rows, so a row the screen does
 * not have leaves the last key empty rather than a hole in the middle. */
static int rail_row(const app_t *a, int i)
{
    const panel_page_t *pg = current_page(a);
    if (!pg || pg->view != PANEL_VIEW_RAIL || i < 0) return -1;
    int n = 0;
    for (int r = 0; r < pg->nrows; r++) {
        if (row_hidden(a, &pg->rows[r])) continue;
        if (n == i) return r;
        n++;
    }
    return -1;
}

/* The rail: the row on soft key i. An empty row has no label and does
 * nothing (the softkey is drawn blank). */
bool panel_rail_row(const app_t *a, int i, const char **label, char *value, size_t cap)
{
    const panel_page_t *pg = current_page(a);
    if (label) *label = NULL;
    if (value && cap) value[0] = 0;
    if (!pg || pg->view != PANEL_VIEW_RAIL) return false;
    int r = rail_row(a, i);
    if (r < 0 || r >= pg->nrows) return false;
    const panel_row_t *row = &pg->rows[r];
    if (!row->label || !row->label[0]) return false;      /* an empty button */
    if (label) *label = row->label;
    if (value && cap) panel_value(a, row, value, cap);
    return true;
}

/* The soft key the selected row is on. */
int panel_rail_cursor(const app_t *a)
{
    const panel_page_t *pg = current_page(a);
    if (!pg || pg->view != PANEL_VIEW_RAIL) return 0;
    int n = 0;
    for (int r = 0; r < pg->nrows; r++) {
        if (row_hidden(a, &pg->rows[r])) continue;
        if (r == a->panel_sel) return n;
        n++;
    }
    return 0;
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
            int r = rail_row(a, k - KEY_F1);
            if (r < 0) return true;                             /* no row on that key */
            const panel_row_t *row = &pg->rows[r];
            if (!row->label || !row->label[0]) return true;     /* an empty key */
            a->panel_sel = (uint8_t)r;
            if (nchoices(row_choices(a, row)) > 1) {
                a->panel_pick = (uint8_t)(r + 1);                /* the modal */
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
        case KEY_RIGHT: {
            const panel_row_t *row = current_row(a);
            panel_step(a, row, +1);
            return true;
        }
        case KEY_LEFT:
            /* The Range key goes back, as it did in the Buzz submenu
             * (decision 0037): it is the way out of a rail. */
            panel_back(a);
            return true;
        case KEY_UTILITY:                  /* out: the Utility menu takes over */
            panel_close(a);
            return false;
        default:
            panel_close(a);
            return false;                 /* leave and do its job */
        }
    }
    switch (k) {
    case KEY_UTILITY: panel_close(a); return false;
    case KEY_UP: case KEY_F1:   panel_move(a, -1); return true;
    case KEY_DOWN: case KEY_F2: panel_move(a, +1); return true;
    case KEY_RIGHT: case KEY_F3: {
        /* A row with choices opens the modal (the whole list at once); a row
         * without them steps. LEFT always steps back one. */
        const panel_row_t *row = current_row(a);
        if (row && nchoices(row_choices(a, row)) > 1 && !a->panel_pick) {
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
