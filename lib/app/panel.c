/* The panel framework. See panel.h for what it is for. */
#include "panel.h"

#include <stdio.h>
#include <string.h>

#include "alarm.h"
#include "app.h"
#include "readout.h"
#include "ui.h"
#include "uivalue.h"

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

/* ---- the field descriptors ------------------------------------------------ */

/* The settings record map's fields (settings_record_map.h).  A test can
 * replace the table, the same way it replaces panel_pages. */
const settings_field_t *panel_fields = settings_fields;
uint8_t panel_nfields = (uint8_t)SETTINGS_NFIELDS;

/* ---- the pages ------------------------------------------------------------- */

/* The page ids, in default_pages[]'s order. */
enum {
    PAGE_MORE = 1,          /* Options (F5) on every screen: the common rail */
    PAGE_DC_CURRENT,        /* Options on DC current: the jack first */
    PAGE_AC_CURRENT,        /* Options on AC current */
    PAGE_MORE2,             /* MORE on the common rail: the second level */
    PAGE_CURRENT2,          /* MORE on the current rail */
    PAGE_ALARM              /* ALARM on the second level: the alarm's own rail */
};

/* A rail holds five keys and BACK takes the last, so four rows is the most
 * a rail can show directly. When there are more than four shared items the
 * first three stay on the rail and MORE on the fourth key opens the rest
 * (docs/decisions.md). */

/* The current functions' page: the jack to measure on. The A-jack ranges
 * are the ones from READOUT_CURRENT_A_FIRST up (readout.h). The beeper
 * moved to this rail's second level (PAGE_CURRENT2) to make room for the
 * jack: five keys hold the jack, two of the shared rows, MORE and BACK. */
static const panel_row_t current_rows[] = {
    { "INPUT", NULL, PANEL_HOOK, PANEL_H_INPUT, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_SPEED, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_THEME, 0, 0, 0, 0, 0, 0, 0 },
    { "MORE", NULL, PANEL_PAGE, PANEL_PAGE_VALUE_MORE, 0, 0, 0, PAGE_CURRENT2, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0, 0, 0, 0 },
};

/* The common page: what Options (F5) opens on every screen. The rows name
 * a setting from the table (uivalue.h), so they are data - a setting on
 * this page is one row of the table and no code at all. Three rows, MORE
 * and BACK: the rest of the settings are on PAGE_MORE2. */
static const panel_row_t common_rows[] = {
    { NULL, NULL, PANEL_SETTING, MI_SPEED, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_BEEPER, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_THEME, 0, 0, 0, 0, 0, 0, 0 },
    { "MORE", NULL, PANEL_PAGE, PANEL_PAGE_VALUE_MORE, 0, 0, 0, PAGE_MORE2, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0, 0, 0, 0 },
};

/* The common rail's second level: the dBm reference (volts only: the row
 * is not offered on other screens), the threshold alarm, and BACK. The
 * alarm's power-up row is an overall preference in the Utility menu. */
static const panel_row_t more_rows[] = {
    { "dBm REF", NULL, PANEL_SETTING, MI_DBM_REF, 0, 0, 0, 0, PANEL_NEED_VOLTS, 0, 0 },
    { "ALARM", NULL, PANEL_PAGE, PANEL_PAGE_VALUE_ALARM, 0, 0, 0, PAGE_ALARM, PANEL_NEED_ALARM, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0, 0, 0, 0 },
};

/* The current rail's second level: the beeper, the alarm and BACK. The
 * dBm reference is not offered here (the dBm maths is volts). */
static const panel_row_t current_more_rows[] = {
    { NULL, NULL, PANEL_SETTING, MI_BEEPER, 0, 0, 0, 0, 0, 0, 0 },
    { "ALARM", NULL, PANEL_PAGE, PANEL_PAGE_VALUE_ALARM, 0, 0, 0, PAGE_ALARM, PANEL_NEED_ALARM, 0, 0 },
    { "", NULL, PANEL_INFO, 0, 0, 0, 0, 0, 0, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0, 0, 0, 0 },
};

/* The threshold alarm's own rail: the alarm, its threshold, the increment
 * and the sign (on the screens that read negative). The reading stays on
 * screen while the alarm is set up - which is the point of it. */
static const panel_row_t alarm_rows[] = {
    { "ALARM", NULL, PANEL_SETTING, MI_ALARM_ARMED, 0, 0, 0, 0, PANEL_NEED_ALARM, 0, 0 },
    { "THRES", NULL, PANEL_SETTING, MI_ALARM_THRESH, 0, 0, 0, 0, PANEL_NEED_ALARM, 0, 0 },
    { "STEP", NULL, PANEL_SETTING, MI_ALARM_STEP, 0, 0, 0, 0, PANEL_NEED_ALARM, 0, 0 },
    { "SIGN", NULL, PANEL_SETTING, MI_ALARM_SIGN, 0, 0, 0, 0, PANEL_NEED_BIPOLAR, 0, 0 },
    { "BACK", NULL, PANEL_BACK, 0, 0, 0, 0, 0, 0, 0, 0 },
};

static const panel_page_t default_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_FULL },   /* 0: unused */
    { "OPTIONS", common_rows, 5, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL },
    { "DC CURRENT", current_rows, 5, MEAS_DCI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
    { "AC CURRENT", current_rows, 5, MEAS_ACI, PANEL_NEED_AJACK, PANEL_VIEW_RAIL },
    { "MORE", more_rows, 4, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL },
    { "MORE", current_more_rows, 4, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_RAIL },
    { "ALARM", alarm_rows, 5, PANEL_ANY, PANEL_NEED_ALARM, PANEL_VIEW_RAIL },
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
    case PANEL_NEED_VOLTS: return a->fn == MEAS_DCV || a->fn == MEAS_ACV;
    case PANEL_NEED_ALARM: return alarm_has(a);
    case PANEL_NEED_BIPOLAR: return alarm_bipolar(a);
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
        if (pg->owner == fn) {
            if (page_available(a, pg)) return i;
            break;              /* not offered: the common page, or none */
        }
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

/* A row's needs of the board, before looking at what it opens. */
static bool row_need_ok(const app_t *a, const panel_row_t *row)
{
    switch (row->need) {
    case PANEL_NEED_VOLTS: return a->fn == MEAS_DCV || a->fn == MEAS_ACV;
    case PANEL_NEED_AJACK: return app_jack_avail(a);
    case PANEL_NEED_ALARM: return alarm_has(a);
    case PANEL_NEED_BIPOLAR: return alarm_bipolar(a);
    default: return true;
    }
}

static const char *row_label(const panel_row_t *row);

/* Does the page have anything to offer? A page whose only rows are blank
 * or BACK/EXIT is no page at all: continuity's second level has no dBm
 * reference and no alarm, so its MORE row is not drawn (decisions.md). */
static bool page_has_content(const app_t *a, const panel_page_t *pg)
{
    if (!pg) return false;
    for (int i = 0; i < pg->nrows; i++) {
        const panel_row_t *row = &pg->rows[i];
        if (row->kind == PANEL_BACK || row->kind == PANEL_EXIT) continue;
        if (!row_need_ok(a, row)) continue;
        const char *lab = row_label(row);
        if (lab && lab[0]) return true;
    }
    return false;
}

/* A row that does not apply to this screen is not there: the soft key is
 * blank, and the cursor steps over it. A page row whose page has nothing
 * on it is not there either. */
static bool row_available(const app_t *a, const panel_row_t *row)
{
    if (!row_need_ok(a, row)) return false;
    if (row->kind == PANEL_PAGE) {
        const panel_page_t *pg = page_by_id(row->page);
        if (!pg || !page_available(a, pg) || !page_has_content(a, pg)) return false;
    }
    return true;
}

/* A row's choices: its own, or a hook's. */
static const panel_choice_t *row_choices(const app_t *a, const panel_row_t *row)
{
    (void)a;
    return row->kind == PANEL_HOOK ? panel_hook_choices(row->slot) : row->choices;
}

/* The record-map field a row names, or NULL (an empty map, or a bad index
 * in a table). */
static const settings_field_t *row_field(const panel_row_t *row)
{
    if (!panel_fields || row->field >= panel_nfields) return NULL;
    return &panel_fields[row->field];
}

/* A per-function field is indexed by the function being measured; any other
 * field by the row's own element index. */
static uint8_t row_field_index(const app_t *a, const settings_field_t *f,
                               const panel_row_t *row)
{
    return (f->flags & SETTINGS_FIELD_PER_FN) ? (uint8_t)a->fn : row->elem;
}

static int16_t row_value(const app_t *a, const panel_row_t *row)
{
    if (row->kind == PANEL_HOOK) return panel_hook_value(a, row->slot);
    if (row->kind == PANEL_SETTING) return (int16_t)uivalue_get(a, row->slot);
    const settings_field_t *f = row_field(row);
    if (!f) return 0;
    uint8_t idx = row_field_index(a, f, row);
    int32_t v = (f->flags & SETTINGS_FIELD_SIGNED)
              ? settings_field_get_signed(a->extra, f, idx)
              : (int32_t)settings_field_get(a->extra, f, idx);
    /* a field's value is a number the row gave a range for: a record from
     * the flash can hold anything, so it is clamped here */
    if (row->kind == PANEL_NUM) {
        if (v < row->min) v = row->min;
        if (v > row->max) v = row->max;
    }
    return (int16_t)v;
}

static void row_set(app_t *a, const panel_row_t *row, int16_t v)
{
    if (row->kind == PANEL_HOOK) {
        panel_hook_set(a, row->slot, v);
    } else if (row->kind == PANEL_SETTING) {
        uivalue_set(a, row->slot, v);
    } else {
        const settings_field_t *f = row_field(row);
        if (f) settings_field_set(a->extra, f, row_field_index(a, f, row), (uint32_t)(int32_t)v);
    }
}

/* A row's label: its own, or (a setting row) the Utility menu's. */
static const char *row_label(const panel_row_t *row)
{
    if (row->label) return row->label;
    if (row->kind == PANEL_SETTING) return uivalue_label(row->slot);
    return NULL;
}

/* The rail's layout: the rows that are there fill the softkeys from F1,
 * and BACK/EXIT keeps the last key (F5). A row that does not apply leaves
 * no gap, so ALARM is on F1 on Frequency's second level. Returns the row's
 * index in the page table, or -1 for an empty key. */
static int rail_row_index(const app_t *a, const panel_page_t *pg, int slot)
{
    if (!pg || slot < 0 || slot >= PANEL_RAIL_ROWS) return -1;
    int content = 0, last_control = -1;
    for (int i = 0; i < pg->nrows; i++) {
        const panel_row_t *row = &pg->rows[i];
        if (!row_available(a, row)) continue;
        const char *lab = row_label(row);
        if (!lab || !lab[0]) continue;
        if (row->kind == PANEL_BACK || row->kind == PANEL_EXIT) {
            last_control = i;
            continue;
        }
        if (content == slot) return i;
        content++;
    }
    return (last_control >= 0 && slot == PANEL_RAIL_ROWS - 1) ? last_control : -1;
}

/* How many choices a row offers: its own, a hook's, or a setting's. */
static int row_choice_count(const app_t *a, const panel_row_t *row)
{
    if (row->kind == PANEL_SETTING) return uivalue_choices(a, row->slot);
    return nchoices(row_choices(a, row));
}

/* The name of the choice a value stands for. */
static const char *choice_name(const panel_choice_t *c, int16_t v)
{
    if (c) for (int i = 0; c[i].name; i++) if (c[i].value == v) return c[i].name;
    return NULL;
}

/* The Options rails form a chain linked by MORE: the first level, its
 * second level, and so on. A MORE row says where its rail sits in that
 * chain: "1/2" is the first of two rails inside Options, and the last
 * rail needs no MORE row. Pages opened from a rail by their own row
 * (ALARM) are not MORE rails and are not counted. */
static void page_more_walk(const app_t *a, uint8_t id, uint8_t *path, int depth,
                           uint8_t cur, uint8_t *total, uint8_t *cur_idx)
{
    if (id == 0 || id >= panel_npages || depth >= 8) return;
    for (int i = 0; i < depth; i++) if (path[i] == id) return;
    const panel_page_t *pg = page_by_id(id);
    if (!pg || !page_available(a, pg) || !page_has_content(a, pg)) return;
    path[depth] = id;
    (*total)++;
    if (id == cur) *cur_idx = *total;
    for (int i = 0; i < pg->nrows; i++) {
        const panel_row_t *row = &pg->rows[i];
        if (row->kind != PANEL_PAGE || row->slot != PANEL_PAGE_VALUE_MORE ||
            !row_available(a, row)) continue;
        page_more_walk(a, row->page, path, depth + 1, cur, total, cur_idx);
    }
}

static void page_more_text(const app_t *a, char *out, size_t cap)
{
    uint8_t cur = a->panel_level ? a->panel_stack[a->panel_level - 1] : 0;
    uint8_t root = a->panel_level ? a->panel_stack[0] : cur;
    uint8_t path[8], total = 0, idx = 0;
    page_more_walk(a, root, path, 0, cur, &total, &idx);
    if (!total) total = 1;
    if (!idx) idx = 1;
    snprintf(out, cap, "%u/%u", (unsigned)idx, (unsigned)total);
}

/* The Options rail's ALARM button: its threshold when armed, prefixed
 * with "±" when the alarm covers both signs, and OFF when not. The alarm
 * rail's own ALARM row is the setting itself (ON/OFF). */
static void alarm_state_text(const app_t *a, char *out, size_t cap)
{
    if (alarm_armed(a)) {
        char t[24];
        alarm_threshold_text(a, t, sizeof t);
        snprintf(out, cap, "%s%s", alarm_either_sign(a) ? "\xC2\xB1" : "", t);
    } else snprintf(out, cap, "OFF");
}

/* A row's value, as it is shown. */
static void panel_value(const app_t *a, const panel_row_t *row, char *out, size_t cap)
{
    int16_t v = row_value(a, row);
    const panel_choice_t *c = row_choices(a, row);
    const char *nm = choice_name(c, v);
    out[0] = 0;
    switch (row->kind) {
    case PANEL_SETTING:
        uivalue_text(a, row->slot, out, cap);    /* the setting's own text */
        break;
    case PANEL_CHOICE:
    case PANEL_NUM:
    case PANEL_HOOK:
        if (nm) snprintf(out, cap, "%s", nm);
        else snprintf(out, cap, "%d", (int)v);
        break;
    case PANEL_INFO:
        if (row->choices && row->choices[0].name) snprintf(out, cap, "%s", row->choices[0].name);
        break;
    case PANEL_PAGE:
        if (row->slot == PANEL_PAGE_VALUE_ALARM) alarm_state_text(a, out, cap);
        else if (row->slot == PANEL_PAGE_VALUE_MORE) page_more_text(a, out, cap);
        break;                                       /* no ">" glyph: a page summary or blank */
    default: break;
    }
}

/* ---- the panel ------------------------------------------------------------- */

/* Where the cursor starts on a page: the first key that is there (a rail's
 * empty or unavailable rows are blank keys and the cursor must not sit on
 * one, docs/decisions.md). In a rail the cursor is a soft-key slot; on a
 * full page it is a row index. */
static int first_row(const app_t *a, const panel_page_t *pg)
{
    if (!pg) return 0;
    if (pg->view == PANEL_VIEW_RAIL) {
        for (int slot = 0; slot < PANEL_RAIL_ROWS; slot++)
            if (rail_row_index(a, pg, slot) >= 0) return slot;
    }
    return 0;
}

bool panel_open(struct app *a, uint8_t page)
{
    if (page == PANEL_NONE || page >= panel_npages) return false;
    a->panel_level = 1;
    a->panel_stack[0] = page;
    a->panel_sel = (uint8_t)first_row(a, page_by_id(page));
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
    a->panel_sel = (uint8_t)first_row(a, current_page(a));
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
        a->panel_sel = (uint8_t)first_row(a, current_page(a));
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
    int16_t v = row_value(a, row);
    switch (row->kind) {
    case PANEL_SETTING:
        uivalue_adjust(a, row->slot, dir);          /* the setting steps itself */
        break;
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
    if (!row) return 0;
    if (row->kind == PANEL_SETTING) return uivalue_choices(a, row->slot);
    return nchoices(row_choices(a, row));
}

/* The name of a choice: the text the row's own value would show, for the
 * value this choice stands for. */
int panel_pick_name(const app_t *a, int i, char *out, size_t cap)
{
    const panel_row_t *row = pick_row(a);
    if (!out || !cap) return 0;
    out[0] = 0;
    if (!row) return 0;
    if (row->kind == PANEL_SETTING) {
        uivalue_text_of(a, row->slot, uivalue_choice_value(a, row->slot, i), out, cap);
        return (int)strlen(out);
    }
    const panel_choice_t *c = row_choices(a, row);
    if (!c || i < 0 || i >= nchoices(c)) return 0;
    snprintf(out, cap, "%s", c[i].name);
    return (int)strlen(out);
}

/* The choice under the cursor in the picker, and the one it stands for. */
static int pick_index(const app_t *a)
{
    const panel_row_t *row = pick_row(a);
    if (!row) return 0;
    if (row->kind == PANEL_SETTING) {
        /* A setting's value is not always its choice's number: the speed is
         * shown from HIGH down, so the row says which choice a value is. */
        int v = uivalue_get(a, row->slot);
        int n = uivalue_choices(a, row->slot);
        int idx = uivalue_choice_index(a, row->slot, v);
        return (idx < 0 || idx >= n) ? 0 : idx;
    }
    const panel_choice_t *c = row_choices(a, row);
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
    if (row->kind == PANEL_SETTING) {
        int n = uivalue_choices(a, row->slot);
        if (n < 1) return;
        int idx = pick_index(a) + dir;
        if (idx < 0) idx = n - 1;                 /* it wraps round */
        if (idx >= n) idx = 0;
        uivalue_set(a, row->slot, uivalue_choice_value(a, row->slot, idx));
        a->dirty = true;
        return;
    }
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

/* What a row's own key does: a row with a list of choices opens the modal
 * (the whole list at once), a row without one steps, and BACK and EXIT do
 * their own thing. The key that owns the modal is the row's own key, so
 * pressing it again cycles the choices: in a rail that is the soft key the
 * row sits on, in a full page it is F3. The caller has set the cursor. */
static void activate_row(app_t *a, int row_idx, app_key_t owner)
{
    const panel_page_t *pg = current_page(a);
    if (!pg || row_idx < 0 || row_idx >= pg->nrows) return;
    const panel_row_t *row = &pg->rows[row_idx];
    if (!row_available(a, row)) return;                   /* not on this screen */
    const char *lab = row_label(row);
    if (!lab || !lab[0]) return;                          /* an empty key */
    if (row_choice_count(a, row) > 1) {
        a->panel_pick = (uint8_t)(row_idx + 1);           /* the modal */
        a->panel_owner = owner;                           /* it cycles the choices */
        a->dirty = true;
        return;
    }
    panel_step(a, row, +1);
}

static void row_activate(app_t *a, int i)
{
    a->panel_sel = (uint8_t)i;
    activate_row(a, i, KEY_F3);
}

/* The rail: the row on soft key i. An empty row has no label and does
 * nothing (the softkey is drawn blank). */
bool panel_rail_row(const app_t *a, int i, const char **label, char *value, size_t cap)
{
    const panel_page_t *pg = current_page(a);
    if (label) *label = NULL;
    if (value && cap) value[0] = 0;
    if (!pg || pg->view != PANEL_VIEW_RAIL) return false;
    int idx = rail_row_index(a, pg, i);
    if (idx < 0) return false;
    const panel_row_t *row = &pg->rows[idx];
    if (label) *label = row_label(row);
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
 * under it). The alarm submenu did this by hand (docs/ui-panel-framework.md).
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
         * Range key (KEY_LEFT) takes the highlighted one and closes.
         *
         * The modal belongs to the key that opened it: any other soft key
         * closes it, the way F5 does, and does nothing else. */
        switch (k) {
        case KEY_UP:   pick_move(a, -1); return true;
        case KEY_DOWN: case KEY_RIGHT: pick_move(a, +1); return true;
        case KEY_LEFT: pick_close(a); return true;     /* the Range key: take it */
        case KEY_F5:   pick_close(a); return true;     /* and close */
        case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4:
            if (k == a->panel_owner) pick_move(a, +1); /* the owner cycles */
            else pick_close(a);                        /* another key closes it */
            return true;
        default: panel_close(a); return false;
        }
    }
    const panel_page_t *pg = current_page(a);
    if (pg && pg->view == PANEL_VIEW_RAIL) {
        switch (k) {
        case KEY_F1: case KEY_F2: case KEY_F3: case KEY_F4: case KEY_F5: {
            /* The soft keys are the rows; the cursor is the key slot. */
            int slot = k - KEY_F1;
            int idx = rail_row_index(a, pg, slot);
            if (idx >= 0) {
                a->panel_sel = (uint8_t)slot;
                activate_row(a, idx, (app_key_t)(KEY_F1 + slot));
            }
            return true;
        }
        case KEY_UP: case KEY_DOWN: {
            /* The arrows are the cursor: they move along the softkeys, so
             * the row that LEFT and RIGHT change can be chosen. An empty
             * slot is no key at all, so the cursor steps over it - it would
             * otherwise sit on a softkey that is not drawn, and the
             * highlight would vanish. */
            int sel = a->panel_sel;
            for (int i = 0; i < PANEL_RAIL_ROWS; i++) {
                sel += (k == KEY_DOWN ? 1 : -1);
                if (sel < 0) sel = PANEL_RAIL_ROWS - 1;
                if (sel >= PANEL_RAIL_ROWS) sel = 0;
                if (rail_row_index(a, pg, sel) >= 0) break;   /* a real key */
            }
            a->panel_sel = (uint8_t)sel;
            a->dirty = true;
            return true;
        }
        case KEY_RIGHT: case KEY_LEFT: {
            /* The Range key does what the row under the cursor's own key
             * does: it opens the row's modal, or steps the row. */
            int idx = rail_row_index(a, pg, a->panel_sel);
            if (idx >= 0) activate_row(a, idx, (app_key_t)(KEY_F1 + a->panel_sel));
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
    case KEY_RIGHT: case KEY_F3:
        /* A row with choices opens the modal (the whole list at once); a row
         * without them steps. */
        row_activate(a, a->panel_sel);
        return true;
    case KEY_F4:  panel_step(a, current_row(a), -1); return true;
    case KEY_LEFT:
        /* The Range key does what the highlighted row's own key does. */
        row_activate(a, a->panel_sel);
        return true;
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
        const panel_row_t *row = &pg->rows[first + i];
        lp[i] = row_available(a, row) ? row_label(row) : "";
        panel_value(a, row, val[i], sizeof val[i]);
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
    int n = panel_pick_count(a);
    if (n < 1) return;
    int sel = pick_index(a);
    /* The box draws a window of a long list, so it is given exactly that
     * window and the whole list's length. It used to be given the first
     * PANEL_MAXROWS names only, which stopped the box at the end of them:
     * the dBm reference's 800 to 8000 ohms cycled round and showed on the
     * soft key, but were never drawn. */
    int rows = n > UI_MODAL_ROWS ? UI_MODAL_ROWS : n;
    int first = ui_modal_first(sel, n);
    const char *names[UI_MODAL_ROWS];
    char namebuf[UI_MODAL_ROWS][16];
    for (int i = 0; i < rows; i++) {
        panel_pick_name(a, first + i, namebuf[i], sizeof namebuf[i]);
        names[i] = namebuf[i];
    }
    const panel_row_t *row = pick_row(a);
    screen_modal_pick(f, th, (row && row_label(row)) ? row_label(row) : (pg ? pg->title : ""),
                      names, rows, sel - first);
}
