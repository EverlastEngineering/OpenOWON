/* See setreg.h. */
#include "setreg.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buzz.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

static const sr_def_t defs[] = {
    { "backlight",       MI_BACKLIGHT,    SR_INT,    10, 100, 10 , 0},
    { "dim",             MI_DIM,          SR_ENUM,   0, MENU_NDIM - 1, 1 , 0},
    { "auto_off",        MI_AUTO_OFF,     SR_ENUM,   0, PWR_NAUTO - 1, 1 , 0},
    { "theme",           MI_THEME,        SR_ENUM,   0, APP_NTHEMES - 1, 1 , 0},
    { "bargraph",        MI_BARGRAPH,     SR_ENUM,   0, APP_NBAR - 1, 1 , 0},   /* OFF, ON, CENTRE (issue #38) */
    { "fixed_digits",    MI_DIGITS,       SR_BOOL,   0, 1, 1 , 0},
    { "hires",           MI_HIRES,        SR_BOOL,   0, 1, 1 , 0},
    { "batt_gauge",      MI_BATT_GAUGE,   SR_ENUM,   0, APP_NGAUGE - 1, 1 , 0},
    { "low_batt_off",    MI_LOWBATT_OFF,  SR_BOOL,   0, 1, 1 , 0},
    { "speed",           MI_SPEED,        SR_ENUM,   0, APP_NSPEED - 1, 1 , 0},   /* by stored code: VLO 3, ULO 4 (issue #70) */
    { "f5_key",          MI_F5_KEY,       SR_ENUM,   0, F5_N - 1, 1 , 0},
    { "cont_threshold",  MI_THRESHOLD,    SR_INT,    1, 1000, 1 , 0},
    { "diode_threshold", MI_DIODE_TH,     SR_INT,    APP_DIODE_TH_MIN, APP_DIODE_TH_MAX, 1 , 0},
    { "temp_unit",       MI_TEMP_UNIT,    SR_ENUM,   0, 2, 1 , 0},
    { "cj_offset",       MI_CJ_OFFSET,    SR_INT,    -APP_CJ_OFFSET_MAX, APP_CJ_OFFSET_MAX, 1 , 0},
    { "rtd_leads",       MI_RTD_LEADS,    SR_INT,    0, APP_RTD_LEAD_MAX_MOHM, APP_RTD_LEAD_STEP , 0},
    { "dbm_ref",         MI_DBM_REF,      SR_ENUM,   0, MEAS_NRREF - 1, 1 , 0},
    { "db_ref",          MI_DB_REF,       SR_INT,    -APP_DB_REF_MAX_CENTI, APP_DB_REF_MAX_CENTI, 1 , 0},   /* 0.01 dBm (issue #28) */
    /* B64: the Buzz alarm, one name per screen (docs/logs/0038a). The last
     * column is the alarm's screen: 1 is DC volts, 2 AC volts and so on
     * (buzz_screens[]); the values are in that screen's own base unit. */
    { "buzz_threshold",          MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 1 },
    { "buzz_threshold_acv",      MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 2 },
    { "buzz_threshold_dci",      MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 3 },
    { "buzz_threshold_aci",      MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 4 },
    { "buzz_threshold_ohm",      MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 5 },
    { "buzz_threshold_cap",      MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 6 },
    { "buzz_threshold_freq",     MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 7 },
    { "buzz_threshold_freq_period", MI_BUZZ_TH, SR_INT, 0, 100000000, 1, 8 },
    { "buzz_threshold_temp",     MI_BUZZ_TH,   SR_INT,  0, 100000000, 1, 9 },
    { "buzz_step",               MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 1 },
    { "buzz_step_acv",           MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 2 },
    { "buzz_step_dci",           MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 3 },
    { "buzz_step_aci",           MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 4 },
    { "buzz_step_ohm",           MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 5 },
    { "buzz_step_cap",           MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 6 },
    { "buzz_step_freq",          MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 7 },
    { "buzz_step_freq_period",   MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 8 },
    { "buzz_step_temp",          MI_BUZZ_STEP, SR_ENUM, 0, 7, 1, 9 },
    { "buzz_sign",               MI_BUZZ_SIGN, SR_ENUM, 0, 1, 1, 1 },
    { "buzz_sign_dci",           MI_BUZZ_SIGN, SR_ENUM, 0, 1, 1, 3 },
    { "buzz_sign_temp",          MI_BUZZ_SIGN, SR_ENUM, 0, 1, 1, 9 },
    { "buzz_powerup",            MI_BUZZ_PWR,  SR_BOOL, 0, 1, 1, 0 },
    { "beeper",          MI_BEEPER,       SR_BOOL,   0, 1, 1 , 0},
    { "beep_pitch",      MI_BEEP_PITCH,   SR_INT,    SND_PITCH_MIN, SND_PITCH_MAX, 10 , 0},
    { "beep_volume",     MI_BEEP_VOL,     SR_INT,    SND_VOL_MIN, 100, SND_VOL_STEP , 0},
    { "beep_style",      MI_BEEP_STYLE,   SR_ENUM,   0, SND_NSTYLE - 1, 1 , 0},
    { "beep_attack",     MI_BEEP_ATTACK,  SR_INT,    0, 50, 1 , 0},
    { "beep_release",    MI_BEEP_RELEASE, SR_INT,    0, 300, 1 , 0},
    { "beep_glide",      MI_BEEP_GLIDE,   SR_INT,    -50, 50, 1 , 0},
    { "beep_pattern",    MI_BEEP_PATTERN, SR_ENUM,   0, SND_NPAT - 1, 1 , 0},
    { "click_len",       MI_CLICK_LEN,    SR_INT,    10, 80, 1 , 0},
    { "click_volume",    MI_CLICK_VOL,    SR_INT,    0, 100, SND_VOL_STEP , 0},
    { "wifi",            MI_WIFI,         SR_BOOL,   0, 1, 1 , 0},
    { "wifi_setup",      MI_WIFI_SETUP,   SR_ACTION, 0, 1, 1 , 0},
    { "baud",            MI_BAUD,         SR_ENUM,   0, MENU_NBAUD - 1, 1 , 0},
    { "terminal",        MI_TERMINAL,     SR_BOOL,   0, 1, 1 , 0},
    { "power_off",       MI_POWER_OFF,    SR_ACTION, 0, 1, 1 , 0},
    { "defaults",        MI_DEFAULTS,     SR_ACTION, 0, 1, 1 , 0},
    { "version",         MI_VERSION,      SR_TEXT,   0, 0, 0 , 0},
    { "model",           MI_MODEL,        SR_TEXT,   0, 0, 0 , 0},
    { "clock",           MI_CLOCK,        SR_TEXT,   0, 0, 0 , 0},
    { "serial",          MI_SERIAL,       SR_TEXT,   0, 0, 0 , 0},
    { "cal",             MI_CAL,          SR_TEXT,   0, 0, 0 , 0},
    { "battery",         MI_BATTERY,      SR_TEXT,   0, 0, 0 , 0},
    { "serial_show",     MI_SERIAL_SHOW,  SR_ENUM,   0, APP_NSERIAL - 1, 1 , 0},   /* issue #19 */
};
#define NDEFS (int)(sizeof defs / sizeof defs[0])

int setreg_count(void) { return NDEFS; }
const sr_def_t *setreg_def(int i) { return i >= 0 && i < NDEFS ? &defs[i] : NULL; }

const sr_def_t *setreg_find(const char *name)
{
    for (int i = 0; i < NDEFS; i++) if (name && strcmp(defs[i].name, name) == 0) return &defs[i];
    return NULL;
}

/* The screen a Buzz setting is about: its own, or the one on show. */
static int buzz_screen_of(const app_t *a, const sr_def_t *d)
{
    return d->screen ? (int)d->screen - 1 : buzz_index(a);
}

int setreg_get(const app_t *a, const sr_def_t *d)
{
    switch (d->item) {
    case MI_BACKLIGHT:    return a->backlight_pct;
    case MI_DIM:          return a->dim_idx;
    case MI_AUTO_OFF:     return a->auto_off_idx;
    case MI_LOWBATT_OFF:  return a->low_batt_off;
    case MI_THEME:        return a->theme_idx;
    case MI_BARGRAPH:     return a->bargraph;
    case MI_DIGITS:       return a->fixed_digits;
    case MI_HIRES:        return a->hires;
    case MI_BATT_GAUGE:   return a->batt_gauge;
    case MI_SPEED:        return a->rate;
    case MI_F5_KEY:       return a->f5_key;
    case MI_SERIAL_SHOW:  return a->serial_show;
    case MI_THRESHOLD:    return a->cont_threshold;
    case MI_DIODE_TH:     return a->diode_th_dv;
    case MI_TEMP_UNIT:    return (int)a->temp_unit;
    case MI_CJ_OFFSET:    return a->cj_offset_dc;
    case MI_RTD_LEADS:    return a->rtd_lead_mohm;
    case MI_DBM_REF:      return a->rref_idx;
    case MI_DB_REF:       return a->db_ref_centi;
    case MI_BUZZ_TH:      return (int)buzz_threshold_at(a, buzz_screen_of(a, d));   /* B64 */
    case MI_BUZZ_STEP:    return buzz_step_at(a, buzz_screen_of(a, d));
    case MI_BUZZ_SIGN:    return buzz_sign_at(a, buzz_screen_of(a, d)) ? 1 : 0;
    case MI_BUZZ_PWR:     return a->buzz_powerup ? 1 : 0;
    case MI_BEEPER:       return a->beeper;
    case MI_BEEP_PITCH:   return sound_pitch(&a->snd);
    case MI_BEEP_VOL:     return a->snd.volume;
    case MI_BEEP_STYLE:   return (int)a->snd.style;
    case MI_BEEP_ATTACK:  return a->snd.attack_ms;
    case MI_BEEP_RELEASE: return a->snd.release_ms;
    case MI_BEEP_GLIDE:   return a->snd.glide_pct;
    case MI_BEEP_PATTERN: return (int)a->snd.pattern;
    case MI_CLICK_LEN:    return a->snd.click_ms;
    case MI_CLICK_VOL:    return a->snd.click_vol;
    case MI_WIFI:         return a->wifi_on;
    case MI_BAUD:         return a->baud_idx;
    case MI_TERMINAL:     return a->terminal;
    default:              return 0;
    }
}

void setreg_text(const app_t *a, const sr_def_t *d, char *out, size_t cap)
{
    switch (d->item) {                       /* B64: the alarm's own texts */
    case MI_BUZZ_TH:   buzz_threshold_text_at(a, buzz_screen_of(a, d), out, cap); return;
    case MI_BUZZ_STEP: buzz_step_text_at(a, buzz_screen_of(a, d), buzz_step_at(a, buzz_screen_of(a, d)), out, cap); return;
    case MI_BUZZ_SIGN: snprintf(out, cap, "%s", buzz_sign_at(a, buzz_screen_of(a, d)) ? "\xC2\xB1" : "+"); return;
    case MI_BUZZ_PWR:  snprintf(out, cap, "%s", a->buzz_powerup ? "ON" : "OFF"); return;
    default: break;
    }
    menu_value(a, d->item, out, cap);
}

int setreg_set(app_t *a, const sr_def_t *d, int v)
{
    if (!d) return SCPI_E_PARAM;
    if (d->type == SR_TEXT) return SCPI_E_SETTINGS;
    if (d->type == SR_ACTION) {
        if (d->item == MI_POWER_OFF) {                    /* B48 */
            if (!a->p->power_off) return SCPI_E_SETTINGS;
            pwr_request(&a->pwr);
        } else if (d->item == MI_DEFAULTS) app_factory_defaults(a);
        else if (d->item == MI_WIFI_SETUP) a->wifi_setup_req++;   /* the ESP32 sees setup= change */
        a->dirty = true;
        return 0;
    }
    if (v < d->min || v > d->max) return SCPI_E_RANGE;
    if (d->item == MI_CLICK_VOL && v && v < SND_VOL_MIN) return SCPI_E_RANGE;   /* OFF or 10-100 */
    switch (d->item) {
    case MI_BACKLIGHT:    a->backlight_pct = (uint8_t)v; break;
    case MI_DIM:          a->dim_idx = (uint8_t)v; break;
    case MI_AUTO_OFF:     a->auto_off_idx = (uint8_t)v; break;
    case MI_LOWBATT_OFF:  a->low_batt_off = v; break;
    case MI_THEME:        a->theme_idx = v; break;
    case MI_BARGRAPH:     a->bargraph = (uint8_t)v; break;
    case MI_DIGITS:       a->fixed_digits = v; break;
    case MI_HIRES:        a->hires = v; break;
    case MI_BATT_GAUGE:   a->batt_gauge = (uint8_t)v; break;
    case MI_SPEED:        a->rate = (uint8_t)v; break;
    case MI_F5_KEY:       a->f5_key = (app_f5_t)v; break;
    case MI_SERIAL_SHOW:  a->serial_show = (uint8_t)v; break;
    case MI_THRESHOLD:    a->cont_threshold = (uint16_t)v; break;
    case MI_DIODE_TH:     a->diode_th_dv = (uint8_t)v; break;
    case MI_TEMP_UNIT:    a->temp_unit = (meas_tunit_t)v; break;
    case MI_CJ_OFFSET:    a->cj_offset_dc = (int8_t)v; break;
    case MI_RTD_LEADS:    a->rtd_lead_mohm = (uint16_t)v; break;
    case MI_DBM_REF:      a->rref_idx = v; break;
    case MI_DB_REF:       a->db_ref_centi = v; break;
    case MI_BUZZ_TH:      buzz_set_threshold_at(a, buzz_screen_of(a, d), v); break;   /* B64 */
    case MI_BUZZ_STEP:    buzz_set_step_at(a, buzz_screen_of(a, d), v); break;
    case MI_BUZZ_SIGN:    buzz_set_sign_at(a, buzz_screen_of(a, d), v != 0); break;
    case MI_BUZZ_PWR:     a->buzz_powerup = (v != 0); break;
    case MI_BEEPER:       a->beeper = v; break;
    case MI_BEEP_PITCH:   a->snd.pitch_hz = (uint16_t)v; break;
    case MI_BEEP_VOL:     a->snd.volume = (uint8_t)v; break;
    case MI_BEEP_STYLE:   sound_style(&a->snd, (snd_style_t)v); break;
    /* the envelope by hand makes the style CUSTOM, as the menu does */
    case MI_BEEP_ATTACK:  a->snd.attack_ms = (uint8_t)v; a->snd.style = SND_CUSTOM; break;
    case MI_BEEP_RELEASE: a->snd.release_ms = (uint16_t)v; a->snd.style = SND_CUSTOM; break;
    case MI_BEEP_GLIDE:   a->snd.glide_pct = (int8_t)v; a->snd.style = SND_CUSTOM; break;
    case MI_BEEP_PATTERN: a->snd.pattern = (snd_pat_t)v; a->snd.style = SND_CUSTOM; break;
    case MI_CLICK_LEN:    a->snd.click_ms = (uint8_t)v; break;
    case MI_CLICK_VOL:    a->snd.click_vol = (uint8_t)v; break;
    case MI_WIFI:         a->wifi_on = (uint8_t)v; break;
    case MI_BAUD:         a->baud_idx = (uint8_t)v; break;
    case MI_TERMINAL:     a->terminal = v; break;
    default:              return SCPI_E_SETTINGS;
    }
    app_apply_prefs(a);
    return 0;
}

/* One option's text for an enum. */
static void enum_text(const sr_def_t *d, int i, char *o, size_t cap)
{
    static const char *const gauge[] = { "AUTO", "ON", "OFF" };
    static const char *const f5[] = { "SPEED", "BEEPER", "THEME", "OFF" };
    static const char *const tunit[] = { "\xC2\xB0" "C", "\xC2\xB0" "F", "K" };
    switch (d->item) {
    case MI_DIM:
        if (!menu_dim_s[i]) snprintf(o, cap, "NEVER");
        else snprintf(o, cap, "%u min", menu_dim_s[i] / 60u);
        break;
    case MI_AUTO_OFF:
        if (!pwr_auto_min[i]) snprintf(o, cap, "NEVER");
        else snprintf(o, cap, "%u min", pwr_auto_min[i]);
        break;
    case MI_THEME:        snprintf(o, cap, "%s", app_themes[i]->name); break;
    case MI_BATT_GAUGE:   snprintf(o, cap, "%s", gauge[i]); break;
    case MI_BARGRAPH:     snprintf(o, cap, "%s", app_bar_name[i]); break;
    case MI_SPEED:        snprintf(o, cap, "%s", app_speed_name[i]); break;
    case MI_F5_KEY:       snprintf(o, cap, "%s", f5[i]); break;
    case MI_SERIAL_SHOW:  snprintf(o, cap, "%s", app_serial_show[i]); break;
    case MI_TEMP_UNIT:    snprintf(o, cap, "%s", tunit[i]); break;
    case MI_DBM_REF:      snprintf(o, cap, "%u \xCE\xA9", meas_dbm_rref[i]); break;
    case MI_BEEP_STYLE:   snprintf(o, cap, "%s", snd_style_name[i]); break;
    case MI_BUZZ_SIGN:    snprintf(o, cap, "%s", i ? "\xC2\xB1" : "+"); break;
    case MI_BEEP_PATTERN: snprintf(o, cap, "%s", snd_pat_name[i]); break;
    case MI_BAUD:         snprintf(o, cap, "%lu", (unsigned long)menu_baud[i]); break;
    default:              o[0] = 0; break;
    }
}

size_t setreg_options(const app_t *a, const sr_def_t *d, char *out, size_t cap)
{
    size_t n = 0;
    if (!cap) return 0;
    out[0] = 0;
    if (d->item == MI_BUZZ_STEP) {            /* B64: the screen's own ladder */
        int sc = buzz_screen_of(a, d);
        const buzz_screen_t *s = buzz_screen(sc);
        for (int i = 0; s && i < s->steps; i++) {
            char t[16];
            buzz_step_text_at(a, sc, i, t, sizeof t);
            int k = snprintf(out + n, cap - n, "%s%s", i ? "/" : "", t);
            if (k < 0 || (size_t)k >= cap - n) break;
            n += (size_t)k;
        }
        return n;
    }
    if (d->type == SR_INT) {
        int k = snprintf(out, cap, "%d/%d/%d", d->min, d->max, d->step);
        return k > 0 ? (size_t)k : 0;
    }
    if (d->type != SR_ENUM) return 0;
    for (int i = d->min; i <= d->max; i++) {
        char t[24];
        enum_text(d, i, t, sizeof t);
        int k = snprintf(out + n, cap - n, "%s%s", i > d->min ? "/" : "", t);
        if (k < 0 || (size_t)k >= cap - n) break;
        n += (size_t)k;
    }
    return n;
}
