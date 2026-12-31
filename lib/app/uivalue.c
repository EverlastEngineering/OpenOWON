/* See uivalue.h: the settings, described once. */
#include "uivalue.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "alarm.h"
#include "app.h"
#include "clock.h"
#include "power.h"
#include "sound.h"
#include "ucal.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

/* ---- the choice lists ------------------------------------------------------ */

/* The lists the settings share. */
static const char *const uv_onoff[] = { "OFF", "ON" };
static const char *const uv_gauge[] = { "AUTO", "ON", "OFF" };
static const char *const uv_tunit[] = { "\xC2\xB0" "C", "\xC2\xB0" "F", "K" };
static const char *const uv_digits[] = { "STOCK", "FIXED" };
static const char *const uv_hires[] = { "OFF", "DC V" };
static const char *const uv_sign[] = { "+", "\xC2\xB1" };

/* ---- the rows that need real behaviour ------------------------------------- */

/* The rows whose text comes from the board, or is computed. Each is one
 * case here, not a case in three places. */
static void uv_hook_text(const app_t *a, uint8_t hook, int value, char *out, size_t cap)
{
    const platform_t *p = a->p;
    switch (hook) {
    case UVH_ALARM_TH:
        alarm_count_text(a, value, out, cap);
        break;
    case UVH_ALARM_STEP:
        alarm_step_text(a, value, out, cap);
        break;
    case UVH_MODEL:
        snprintf(out, cap, "%s", p->model && p->model[0] ? p->model : "UNKNOWN");
        break;
    case UVH_CLOCK: {
        uint32_t t = p->clock_now ? p->clock_now() : 0;
        if (!p->clock_now) snprintf(out, cap, "NONE");
        else if (!t) snprintf(out, cap, "NOT SET");
        else { char b[24]; clock_fmt(b, sizeof b, t, ' '); snprintf(out, cap, "%.16s", b); }
        break;
    }
    case UVH_SERIAL: {
        const char *t = p->serial_number ? p->serial_number : "-";
        size_t n = strlen(t);
        if (a->serial_show == APP_SERIAL_HIDDEN) t = "HIDDEN";
        else if (a->serial_show == APP_SERIAL_LAST4 && n > 4) {
            snprintf(out, cap, "****%s", t + n - 4);
            break;
        }
        snprintf(out, cap, "%s", t);
        break;
    }
    case UVH_CAL: {
        int bad = p->cal_status ? p->cal_status() : -1;
        int user = ucal_count(&a->ucal);           /* B31 */
        if (bad == 0 && user) snprintf(out, cap, "FACTORY + USER %d >", user);
        else if (bad == 0) snprintf(out, cap, "FACTORY >");
        else if (bad > 0) snprintf(out, cap, "%s %d BAD >",
                                   meas_cal_validate(p->cal) ? "FACTORY" : "UNITY", bad);
        else snprintf(out, cap, "UNKNOWN >");
        break;
    }
    case UVH_BATTERY: {
        int mv = p->battery_mv ? p->battery_mv() : -1;
        if (mv < 0) snprintf(out, cap, "NOT MEASURED");
        else if (app_battery_none(a, mv))            /* issue #1 */
            snprintf(out, cap, "NONE  %d.%02d V", mv / 1000, (mv % 1000) / 10);
        else snprintf(out, cap, "%d.%02d V  %d%%", mv / 1000, (mv % 1000) / 10,
                      app_battery_pct(mv));
        break;
    }
    case UVH_WIFI:
        snprintf(out, cap, "%s >", a->wifi.state[0] ? a->wifi.state : "NO LINK");
        break;
    case UVH_POWER_OFF:
        /* an action waiting for its second press (only the row under the cursor) */
        snprintf(out, cap, "%s", a->menu_armed && a->menu_sel == MI_POWER_OFF ? "Press > again"
                                 : a->pwr.st == PWR_FAILED ? "FAILED >" : ">");
        break;
    case UVH_DEFAULTS:
        snprintf(out, cap, "%s", a->menu_armed && a->menu_sel == MI_DEFAULTS ? "Press > again" : ">");
        break;
    default:
        out[0] = 0;
        break;
    }
}

/* The rows a press changes in their own way. Each returns true when the
 * value changed, so the caller knows to push the preferences back. */
static int uv_hook_adjust(app_t *a, uint8_t hook, int dir, uint8_t aux)
{
    switch (hook) {
    case UVH_SOUND:                        /* the beeper's envelope */
        sound_step(&a->snd, aux, dir);
        app_sound(a, aux == 3 ? SND_CLICK : SND_TEST);
        return 1;
    case UVH_PITCH:
        a->snd.pitch_hz = sound_pitch_step(sound_pitch(&a->snd), dir);
        app_sound(a, SND_TEST);
        return 1;
    case UVH_THRESHOLD: {
        uint16_t v = a->cont_threshold;
        if (dir > 0) {
            for (int i = 0; i < MENU_NTHRESH; i++)
                if (menu_thresholds[i] > v) { v = menu_thresholds[i]; break; }
        } else {
            for (int i = MENU_NTHRESH - 1; i >= 0; i--)
                if (menu_thresholds[i] < v) { v = menu_thresholds[i]; break; }
        }
        a->cont_threshold = v;
        return 1;
    }
    case UVH_SPEED:
        a->rate = app_speed_step(a->rate, dir, false);   /* ULO .. HIGH (issue #70) */
        return 1;
    case UVH_STYLE: {                      /* through the menu's order, CUSTOM last */
        int i = 0;
        while (i < SND_NSTYLE && snd_style_order[i] != a->snd.style) i++;
        sound_style(&a->snd, snd_style_order[(i + SND_NSTYLE + dir) % SND_NSTYLE]);
        app_sound(a, SND_TEST);
        return 1;
    }
    case UVH_POWER_OFF: {                   /* B48 */
        if (dir < 0) { a->menu_armed = false; return 0; }
        if (!a->menu_armed) { a->menu_armed = true; return 0; }
        a->menu_armed = false;
        pwr_request(&a->pwr);
        return 1;
    }
    case UVH_DEFAULTS:
        if (dir < 0) { a->menu_armed = false; return 0; }
        if (!a->menu_armed) { a->menu_armed = true; return 0; }
        a->menu_armed = false;
        app_factory_defaults(a);
        return 1;
    case UVH_WIFI:                         /* B42: open the Wi-Fi page */
        if (dir > 0) { a->wifi_page = true; a->hash_valid = false; }
        return 1;
    case UVH_CAL:                          /* B32: open the page */
        if (dir > 0) { a->cal_page = true; a->cal_sel = 0; a->hash_valid = false; }
        return 1;
    case UVH_ALARM_ARMED:
        alarm_set_armed(a, dir > 0);
        return 1;
    case UVH_ALARM_TH: {
        int32_t v = alarm_threshold(a) + dir * alarm_step_value(a);
        int32_t top = alarm_ceiling(a);
        if (v < 0) v = 0;
        if (v > top) v = top;
        alarm_set_threshold(a, v);
        return 1;
    }
    case UVH_ALARM_STEP:
        alarm_set_step_index(a, alarm_step_index(a) + dir);
        return 1;
    case UVH_ALARM_SIGN:
        alarm_set_either_sign(a, dir > 0);
        return 1;
    case UVH_ALARM_PWR:
        alarm_powerup_set(a, dir > 0);
        return 1;
    default:
        return 0;
    }
}

/* The alarm's rows live in the app's own state per screen, not at a fixed
 * offset: their value is the screen's. */
static int uv_alarm_get(const app_t *a, uint8_t hook)
{
    switch (hook) {
    case UVH_ALARM_ARMED: return alarm_armed(a) ? 1 : 0;
    case UVH_ALARM_TH:    return (int)alarm_threshold(a);
    case UVH_ALARM_STEP:  return alarm_step_index(a);
    case UVH_ALARM_SIGN:  return alarm_either_sign(a) ? 1 : 0;
    case UVH_ALARM_PWR:   return alarm_powerup_get(a) ? 1 : 0;
    default:              return -1;
    }
}

static bool uv_is_alarm(uv_hook_t hook)
{
    return hook >= UVH_ALARM_ARMED && hook <= UVH_ALARM_PWR;
}

/* Set an alarm row from a number (SCPI): 0, or the SCPI error. */
static int uv_alarm_set(app_t *a, uint8_t hook, int v)
{
    /* the per-screen rows need a screen with an alarm; power-up is overall */
    if (hook != UVH_ALARM_PWR && !alarm_has(a)) return SCPI_E_SETTINGS;
    switch (hook) {
    case UVH_ALARM_ARMED:
        if (v < 0 || v > 1) return SCPI_E_RANGE;
        if (v && !alarm_threshold(a)) return SCPI_E_SETTINGS;
        alarm_set_armed(a, v != 0);
        return 0;
    case UVH_ALARM_TH:
        if (v < 0 || v > alarm_ceiling(a)) return SCPI_E_RANGE;
        alarm_set_threshold(a, (int32_t)v);
        return 0;
    case UVH_ALARM_STEP:
        if (v < 0 || v >= alarm_nsteps(a)) return SCPI_E_RANGE;
        alarm_set_step_index(a, v);
        return 0;
    case UVH_ALARM_SIGN:
        if (!alarm_bipolar(a) || v < 0 || v > 1) return SCPI_E_RANGE;
        alarm_set_either_sign(a, v != 0);
        return 0;
    case UVH_ALARM_PWR:
        if (v < 0 || v > 1) return SCPI_E_RANGE;
        alarm_powerup_set(a, v != 0);
        return 0;
    default:
        return SCPI_E_SETTINGS;
    }
}

/* ---- the table -------------------------------------------------------------- */

/* The settings, in the Utility menu's order. `off` is where the value lives:
 * an offset into app_t, or into the sound settings (UVF_SND). */
const uivalue_t uivalues[MI_COUNT] = {
    [MI_BACKLIGHT] = { .name = "backlight", .off = offsetof(app_t, backlight_pct), .press = 10,
                       .min = 10, .max = 100, .type = UV_INT, .fmt = UVF_SUFFIX, .tab = "%",
                       .mode = UVM_CLAMP, .flags = UVF_SNAP, .width = 1, .item = MI_BACKLIGHT },
    [MI_DIM] = { .name = "dim", .tab = menu_dim_s, .off = offsetof(app_t, dim_idx), .press = 1,
                  .min = 0, .max = MENU_NDIM - 1, .type = UV_ENUM, .fmt = UVF_MIN16,
                  .mode = UVM_CLAMP, .width = 1, .ntab = MENU_NDIM, .item = MI_DIM },
    [MI_AUTO_OFF] = { .name = "auto_off", .tab = pwr_auto_min, .off = offsetof(app_t, auto_off_idx),
                      .press = 1, .min = 0, .max = PWR_NAUTO - 1, .type = UV_ENUM,
                      .fmt = UVF_MIN8, .mode = UVM_CLAMP, .width = 1, .ntab = PWR_NAUTO,
                      .item = MI_AUTO_OFF },
    [MI_THEME] = { .name = "theme", .off = offsetof(app_t, theme_idx), .press = 1,
                   .min = 0, .max = APP_NTHEMES - 1, .type = UV_ENUM, .fmt = UVF_THEME,
                   .mode = UVM_WRAP, .width = 4, .ntab = APP_NTHEMES, .item = MI_THEME },
    [MI_BARGRAPH] = { .name = "bargraph", .tab = app_bar_name, .off = offsetof(app_t, bargraph),
                      .press = 1, .min = 0, .max = APP_NBAR - 1, .type = UV_ENUM,
                      .fmt = UVF_NAMES, .mode = UVM_WRAP, .width = 1, .ntab = APP_NBAR,
                      .item = MI_BARGRAPH },
    [MI_DIGITS] = { .name = "fixed_digits", .tab = uv_digits, .off = offsetof(app_t, fixed_digits),
                    .press = 1, .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                    .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_DIGITS },
    [MI_HIRES] = { .name = "hires", .tab = uv_hires, .off = offsetof(app_t, hires), .press = 1,
                   .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                   .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_HIRES },
    [MI_BATT_GAUGE] = { .name = "batt_gauge", .tab = uv_gauge, .off = offsetof(app_t, batt_gauge),
                        .press = 1, .min = 0, .max = APP_NGAUGE - 1, .type = UV_ENUM,
                        .fmt = UVF_NAMES, .mode = UVM_WRAP, .width = 1, .ntab = APP_NGAUGE,
                        .item = MI_BATT_GAUGE },
    [MI_LOWBATT_OFF] = { .name = "low_batt_off", .tab = uv_onoff, .off = offsetof(app_t, low_batt_off),
                         .press = 1, .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                         .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_LOWBATT_OFF },
    [MI_SPEED] = { .name = "speed", .tab = app_speed_name, .off = offsetof(app_t, rate), .press = 1,
                   .min = 0, .max = APP_NSPEED - 1, .type = UV_ENUM, .fmt = UVF_NAMES,
                   .mode = UVM_SPECIAL, .hook = UVH_SPEED, .width = 1, .ntab = APP_NSPEED,
                   .item = MI_SPEED },
    [MI_THRESHOLD] = { .name = "cont_threshold", .off = offsetof(app_t, cont_threshold), .press = 1,
                       .min = 1, .max = 1000, .type = UV_INT, .fmt = UVF_SUFFIX, .tab = " \xCE\xA9",
                       .mode = UVM_SPECIAL, .hook = UVH_THRESHOLD, .width = 2,
                       .item = MI_THRESHOLD },
    [MI_DIODE_TH] = { .name = "diode_threshold", .off = offsetof(app_t, diode_th_dv), .press = 1,
                      .min = APP_DIODE_TH_MIN, .max = APP_DIODE_TH_MAX, .type = UV_INT,
                      .fmt = UVF_DEC1_V, .mode = UVM_CLAMP, .width = 1, .item = MI_DIODE_TH },
    [MI_TEMP_UNIT] = { .name = "temp_unit", .tab = uv_tunit, .off = offsetof(app_t, temp_unit),
                       .press = 1, .min = 0, .max = 2, .type = UV_ENUM, .fmt = UVF_NAMES,
                       .mode = UVM_WRAP, .width = 4, .ntab = 3, .item = MI_TEMP_UNIT },
    [MI_RTD_LEADS] = { .name = "rtd_leads", .off = offsetof(app_t, rtd_lead_mohm),
                       .press = APP_RTD_LEAD_STEP, .min = 0, .max = APP_RTD_LEAD_MAX_MOHM,
                       .type = UV_INT, .fmt = UVF_DEC2_OHM,
                       .mode = UVM_CLAMP, .width = 2, .item = MI_RTD_LEADS },
    [MI_CJ_OFFSET] = { .name = "cj_offset", .off = offsetof(app_t, cj_offset_dc), .press = 1,
                       .min = -APP_CJ_OFFSET_MAX, .max = APP_CJ_OFFSET_MAX, .type = UV_INT,
                       .fmt = UVF_DEC1_C, .mode = UVM_CLAMP, .width = 1, .sgn = 1,
                       .item = MI_CJ_OFFSET },
    [MI_DBM_REF] = { .name = "dbm_ref", .tab = meas_dbm_rref, .off = offsetof(app_t, rref_idx),
                     .press = 1, .min = 0, .max = MEAS_NRREF - 1, .type = UV_ENUM,
                     .fmt = UVF_OHM16, .mode = UVM_CLAMP, .width = 4, .ntab = MEAS_NRREF,
                     .item = MI_DBM_REF },
    [MI_DB_REF] = { .name = "db_ref", .off = offsetof(app_t, db_ref_centi), .press = 100,
                    .min = -APP_DB_REF_MAX_CENTI, .max = APP_DB_REF_MAX_CENTI,                     .type = UV_INT, .fmt = UVF_DEC2_DBM, .mode = UVM_CLAMP, .width = 4, .sgn = 1,
                    .item = MI_DB_REF },
    [MI_DB_REF_FINE] = { .off = offsetof(app_t, db_ref_centi), .press = 1,
                         .min = -APP_DB_REF_MAX_CENTI, .max = APP_DB_REF_MAX_CENTI,                          .type = UV_INT, .fmt = UVF_DEC2_DBM, .mode = UVM_CLAMP, .width = 4, .sgn = 1,
                         .item = MI_DB_REF_FINE },
    [MI_BEEPER] = { .name = "beeper", .tab = uv_onoff, .off = offsetof(app_t, beeper), .press = 1,
                    .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                    .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_BEEPER },
    [MI_BEEP_PITCH] = { .name = "beep_pitch", .off = offsetof(sound_t, pitch_hz), .press = 10,
                        .min = SND_PITCH_MIN, .max = SND_PITCH_MAX, .type = UV_INT,
                        .fmt = UVF_SUFFIX, .tab = " Hz", .mode = UVM_SPECIAL, .hook = UVH_PITCH,
                        .flags = UVF_SND, .width = 2, .item = MI_BEEP_PITCH },
    [MI_BEEP_VOL] = { .name = "beep_volume", .off = offsetof(sound_t, volume),
                      .press = SND_VOL_STEP, .min = SND_VOL_MIN, .max = 100,                       .type = UV_INT, .fmt = UVF_SUFFIX, .tab = "%", .mode = UVM_CLAMP,
                      .flags = UVF_SOUND | UVF_SND, .width = 1, .aux = SND_TEST, .item = MI_BEEP_VOL },
    [MI_BEEP_STYLE] = { .name = "beep_style", .tab = snd_style_name, .off = offsetof(sound_t, style),
                        .press = 1, .min = 0, .max = SND_NSTYLE - 1, .type = UV_ENUM,
                        .fmt = UVF_NAMES, .mode = UVM_SPECIAL, .hook = UVH_STYLE,
                        .flags = UVF_SND | UVF_STYLE, .width = 4, .ntab = SND_NSTYLE,
                        .item = MI_BEEP_STYLE },
    [MI_BEEP_ATTACK] = { .name = "beep_attack", .off = offsetof(sound_t, attack_ms), .press = 1,
                         .min = 0, .max = 50, .type = UV_INT, .fmt = UVF_SUFFIX, .tab = " ms",
                         .mode = UVM_SPECIAL, .hook = UVH_SOUND,
                         .flags = UVF_SND | UVF_CUSTOM, .width = 1, .aux = 0, .item = MI_BEEP_ATTACK },
    [MI_BEEP_RELEASE] = { .name = "beep_release", .off = offsetof(sound_t, release_ms), .press = 1,
                          .min = 0, .max = 300, .type = UV_INT, .fmt = UVF_SUFFIX, .tab = " ms",
                          .mode = UVM_SPECIAL, .hook = UVH_SOUND,
                          .flags = UVF_SND | UVF_CUSTOM, .width = 2, .aux = 1, .item = MI_BEEP_RELEASE },
    [MI_BEEP_GLIDE] = { .name = "beep_glide", .off = offsetof(sound_t, glide_pct), .press = 1,
                        .min = -50, .max = 50, .type = UV_INT, .fmt = UVF_PCTSIGN,
                        .mode = UVM_SPECIAL, .hook = UVH_SOUND,
                        .flags = UVF_SND | UVF_CUSTOM, .width = 1, .sgn = 1, .aux = 2,
                        .item = MI_BEEP_GLIDE },
    [MI_BEEP_PATTERN] = { .name = "beep_pattern", .tab = snd_pat_name,
                          .off = offsetof(sound_t, pattern), .press = 1, .min = 0, .max = SND_NPAT - 1,
                          .type = UV_ENUM, .fmt = UVF_NAMES, .mode = UVM_SPECIAL,
                          .hook = UVH_SOUND, .flags = UVF_SND | UVF_CUSTOM, .width = 4,
                          .ntab = SND_NPAT, .aux = 4, .item = MI_BEEP_PATTERN },
    [MI_CLICK_LEN] = { .name = "click_len", .off = offsetof(sound_t, click_ms), .press = 1,
                       .min = 10, .max = 80, .type = UV_INT, .fmt = UVF_SUFFIX, .tab = " ms",
                       .mode = UVM_SPECIAL, .hook = UVH_SOUND, .flags = UVF_SND, .width = 1,
                       .aux = 3, .item = MI_CLICK_LEN },
    [MI_CLICK_VOL] = { .name = "click_volume", .off = offsetof(sound_t, click_vol),
                       .press = SND_VOL_STEP, .min = 0, .max = 100,                        .type = UV_INT, .fmt = UVF_PCTOFF, .mode = UVM_CLAMP,
                       .flags = UVF_SOUND | UVF_SND | UVF_MIN10, .width = 1, .aux = SND_CLICK,
                       .item = MI_CLICK_VOL },
    [MI_WIFI] = { .name = "wifi", .tab = uv_onoff, .off = offsetof(app_t, wifi_on), .press = 1,
                   .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                   .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_WIFI },
    [MI_WIFI_SETUP] = { .name = "wifi_setup", .press = 1, .min = 0, .max = 1,
                        .type = UV_ACTION, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL,
                        .hook = UVH_WIFI, .item = MI_WIFI_SETUP },
    [MI_BAUD] = { .name = "baud", .tab = menu_baud, .off = offsetof(app_t, baud_idx), .press = 1,
                  .min = 0, .max = MENU_NBAUD - 1, .type = UV_ENUM, .fmt = UVF_NUMS32,
                  .mode = UVM_CLAMP, .width = 1, .ntab = MENU_NBAUD, .item = MI_BAUD },
    [MI_TERMINAL] = { .name = "terminal", .tab = uv_onoff, .off = offsetof(app_t, terminal),
                      .press = 1, .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                      .mode = UVM_TOGGLE, .width = 1, .ntab = 2, .item = MI_TERMINAL },
    [MI_POWER_OFF] = { .name = "power_off", .press = 1, .min = 0, .max = 1,
                       .type = UV_ACTION, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL,
                       .hook = UVH_POWER_OFF, .item = MI_POWER_OFF },
    [MI_DEFAULTS] = { .name = "defaults", .press = 1, .min = 0, .max = 1,
                      .type = UV_ACTION, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL,
                      .hook = UVH_DEFAULTS, .item = MI_DEFAULTS },
    [MI_VERSION] = { .name = "version", .tab = APP_VERSION, .min = 0, .max = 0,
                      .type = UV_TEXT, .fmt = UVF_CONST, .mode = UVM_NONE, .item = MI_VERSION },
    [MI_MODEL] = { .name = "model", .min = 0, .max = 0,
                    .type = UV_TEXT, .fmt = UVF_SPECIAL, .mode = UVM_NONE, .hook = UVH_MODEL,
                    .item = MI_MODEL },
    [MI_CLOCK] = { .name = "clock", .min = 0, .max = 0,
                   .type = UV_TEXT, .fmt = UVF_SPECIAL, .mode = UVM_NONE, .hook = UVH_CLOCK,
                   .item = MI_CLOCK },
    [MI_SERIAL] = { .name = "serial", .min = 0, .max = 0,
                    .type = UV_TEXT, .fmt = UVF_SPECIAL, .mode = UVM_NONE, .hook = UVH_SERIAL,
                    .item = MI_SERIAL },
    [MI_SERIAL_SHOW] = { .name = "serial_show", .tab = app_serial_show,
                         .off = offsetof(app_t, serial_show), .press = 1, .min = 0,
                         .max = APP_NSERIAL - 1, .type = UV_ENUM, .fmt = UVF_NAMES,
                         .mode = UVM_WRAP, .width = 1, .ntab = APP_NSERIAL, .item = MI_SERIAL_SHOW },
    [MI_CAL] = { .name = "cal", .press = 1, .min = 0, .max = 0,
                 .type = UV_TEXT, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL, .hook = UVH_CAL,
                 .item = MI_CAL },
    [MI_BATTERY] = { .name = "battery", .min = 0, .max = 0,
                     .type = UV_TEXT, .fmt = UVF_SPECIAL, .mode = UVM_NONE, .hook = UVH_BATTERY,
                     .item = MI_BATTERY },
    [MI_ALARM_ARMED] = { .name = "alarm_armed", .tab = uv_onoff, .press = 1,
                         .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                         .mode = UVM_SPECIAL, .hook = UVH_ALARM_ARMED, .width = 1, .ntab = 2,
                         .item = MI_ALARM_ARMED },
    [MI_ALARM_THRESH] = { .name = "alarm_threshold", .press = 1, .min = 0, .max = 0,
                          .type = UV_INT, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL,
                          .hook = UVH_ALARM_TH, .width = 4, .sgn = 1,
                          .item = MI_ALARM_THRESH },
    [MI_ALARM_STEP] = { .name = "alarm_step", .press = 1, .min = 0, .max = ALARM_DECADES - 1,
                        .type = UV_ENUM, .fmt = UVF_SPECIAL, .mode = UVM_SPECIAL,
                        .hook = UVH_ALARM_STEP, .width = 1, .ntab = ALARM_DECADES,
                        .item = MI_ALARM_STEP },
    [MI_ALARM_SIGN] = { .name = "alarm_sign", .tab = uv_sign, .press = 1,
                        .min = 0, .max = 1, .type = UV_ENUM, .fmt = UVF_NAMES,
                        .mode = UVM_SPECIAL, .hook = UVH_ALARM_SIGN, .width = 1, .ntab = 2,
                        .item = MI_ALARM_SIGN },
    [MI_ALARM_PWR] = { .name = "alarm_powerup", .tab = uv_onoff, .press = 1,
                       .min = 0, .max = 1, .type = UV_BOOL, .fmt = UVF_NAMES,
                       .mode = UVM_SPECIAL, .hook = UVH_ALARM_PWR, .width = 1, .ntab = 2,
                       .item = MI_ALARM_PWR },
};

/* ---- the value -------------------------------------------------------------- */

/* The value of a row, as a number. */
static int uv_raw(const app_t *a, const uivalue_t *u)
{
    const uint8_t *p = (u->flags & UVF_SND) ? (const uint8_t *)&a->snd : (const uint8_t *)a;
    switch (u->width) {
    case 1: return u->sgn ? (int)*(const int8_t *)(p + u->off) : (int)p[u->off];
    case 2: { uint16_t v; memcpy(&v, p + u->off, 2); return u->sgn ? (int)(int16_t)v : (int)v; }
    default: { int32_t v; memcpy(&v, p + u->off, 4); return (int)v; }
    }
}

static void uv_write(app_t *a, const uivalue_t *u, int v)
{
    uint8_t *p = (u->flags & UVF_SND) ? (uint8_t *)&a->snd : (uint8_t *)a;
    switch (u->width) {
    case 1: p[u->off] = (uint8_t)v; break;
    case 2: { uint16_t w = (uint16_t)v; memcpy(p + u->off, &w, 2); break; }
    default: { int32_t w = (int32_t)v; memcpy(p + u->off, &w, 4); break; }
    }
}

int uivalue_get(const app_t *a, int item)
{
    const uivalue_t *u = &uivalues[item];
    if (uv_is_alarm((uv_hook_t)u->hook)) return uv_alarm_get(a, u->hook);
    if (u->type == UV_TEXT || u->type == UV_ACTION) return 0;
    return uv_raw(a, u);
}

/* ---- the text --------------------------------------------------------------- */

/* A value that stands for an entry in a list, held in range: a value out
 * of the list (a setting read back from flash, a value set over SCPI) shows
 * the nearest end of it. */
static int list_index(const uivalue_t *u, int value)
{
    if (value < 0) return 0;
    if (value >= u->ntab) return u->ntab - 1;
    return value;
}

void uivalue_text_of(const app_t *a, int item, int value, char *out, size_t cap)
{
    const uivalue_t *u = &uivalues[item];
    out[0] = 0;
    switch (u->fmt) {
    case UVF_NAMES: {
        const char *const *n = (const char *const *)u->tab;
        int i = list_index(u, value);
        snprintf(out, cap, "%s", n[i]);
        break;
    }
    case UVF_NUMS16: {
        const uint16_t *v = (const uint16_t *)u->tab;
        int i = list_index(u, value);
        snprintf(out, cap, "%u", v[i]);
        break;
    }
    case UVF_NUMS32: {
        const uint32_t *v = (const uint32_t *)u->tab;
        int i = list_index(u, value);
        snprintf(out, cap, "%lu", (unsigned long)v[i]);
        break;
    }
    case UVF_SUFFIX: snprintf(out, cap, "%u%s", (unsigned)value, (const char *)u->tab); break;
    case UVF_PCTOFF: snprintf(out, cap, value ? "%u%%" : "OFF", (unsigned)value); break;
    case UVF_PCTSIGN:
        snprintf(out, cap, value ? "%+d%%" : "OFF", value);
        break;
    case UVF_OHM16: {
        const uint16_t *v = (const uint16_t *)u->tab;
        int i = list_index(u, value);
        snprintf(out, cap, "%u \xCE\xA9", v[i]);
        break;
    }
    case UVF_DEC1_V: snprintf(out, cap, "%u.%u V", (unsigned)value / 10u, (unsigned)value % 10u); break;
    case UVF_DEC1_C: {
        int av = value < 0 ? -value : value;
        snprintf(out, cap, "%s%d.%d \xC2\xB0" "C", value < 0 ? "-" : "+", av / 10, av % 10);
        break;
    }
    case UVF_DEC2_OHM:
        snprintf(out, cap, "%u.%02u \xCE\xA9", (unsigned)value / 1000u,
                 ((unsigned)value % 1000u) / 10u);
        break;
    case UVF_DEC2_DBM: {
        int av = value < 0 ? -value : value;
        snprintf(out, cap, "%s%d.%02d dBm", value < 0 ? "-" : "", av / 100, av % 100);
        break;
    }
    case UVF_THEME: {
        int i = value < 0 ? 0 : (value >= APP_NTHEMES ? APP_NTHEMES - 1 : value);
        snprintf(out, cap, "%s", app_themes[i]->name);
        break;
    }
    case UVF_MIN16: {
        const uint16_t *v = (const uint16_t *)u->tab;
        int i = list_index(u, value);
        if (!v[i]) snprintf(out, cap, "NEVER");
        else snprintf(out, cap, "%u min", v[i] / 60u);
        break;
    }
    case UVF_MIN8: {
        const uint8_t *v = (const uint8_t *)u->tab;
        int i = list_index(u, value);
        if (!v[i]) snprintf(out, cap, "NEVER");
        else snprintf(out, cap, "%u min", v[i]);
        break;
    }
    case UVF_CONST: snprintf(out, cap, "%s", (const char *)u->tab); break;
    default: uv_hook_text(a, u->hook, value, out, cap); break;
    }
}

void uivalue_text(const app_t *a, int item, char *out, size_t cap)
{
    uivalue_text_of(a, item, uivalue_get(a, item), out, cap);
}

/* ---- changing the value ----------------------------------------------------- */

void uivalue_adjust(app_t *a, int item, int dir)
{
    const uivalue_t *u = &uivalues[item];
    dir = dir > 0 ? 1 : -1;
    switch (u->mode) {
    case UVM_NONE:
        return;
    case UVM_SPECIAL:
        if (uv_hook_adjust(a, u->hook, dir, u->aux)) app_apply_prefs(a);
        return;
    case UVM_TOGGLE:
        uv_write(a, u, uivalue_get(a, item) ? 0 : 1);
        break;
    case UVM_WRAP: {
        int span = u->max - u->min + 1;
        int v = uivalue_get(a, item) + dir * (u->press ? u->press : 1);
        while (v > u->max) v -= span;
        while (v < u->min) v += span;
        uv_write(a, u, v);
        break;
    }
    default: {
        int press = u->press ? u->press : 1;
        int v = uivalue_get(a, item) + dir * press;
        if (v < u->min) v = u->min;
        if (v > u->max) v = u->max;
        if (u->flags & UVF_SNAP) v = (v / press) * press;
        uv_write(a, u, v);
        break;
    }
    }
    if (u->flags & UVF_SOUND) app_sound(a, (snd_event_t)u->aux);
    app_apply_prefs(a);
}

/* ---- setting the value (SCPI) ----------------------------------------------- */

int uivalue_set(app_t *a, int item, int v)
{
    const uivalue_t *u = &uivalues[item];
    if (u->type == UV_TEXT) return SCPI_E_SETTINGS;
    if (uv_is_alarm((uv_hook_t)u->hook)) {
        int r = uv_alarm_set(a, u->hook, v);
        if (!r) app_apply_prefs(a);
        return r;
    }
    if (u->type == UV_ACTION) {
        if (item == MI_POWER_OFF) {                    /* B48 */
            if (!a->p->power_off) return SCPI_E_SETTINGS;
            pwr_request(&a->pwr);
        } else if (item == MI_DEFAULTS) app_factory_defaults(a);
        else if (item == MI_WIFI_SETUP) a->wifi_setup_req++;   /* the ESP32 sees setup= change */
        a->dirty = true;
        return 0;
    }
    if (v < u->min || v > u->max) return SCPI_E_RANGE;
    if ((u->flags & UVF_MIN10) && v && v < SND_VOL_MIN) return SCPI_E_RANGE;   /* OFF or 10-100 */
    if (u->flags & UVF_STYLE) sound_style(&a->snd, (snd_style_t)v);
    else {
        uv_write(a, u, v);
        if (u->flags & UVF_CUSTOM) a->snd.style = SND_CUSTOM;
    }
    app_apply_prefs(a);
    return 0;
}

/* ---- the choices (SCPI) ----------------------------------------------------- */

size_t uivalue_options(const app_t *a, int item, char *out, size_t cap)
{
    const uivalue_t *u = &uivalues[item];
    size_t n = 0;
    if (!cap) return 0;
    out[0] = 0;
    if (item == MI_ALARM_THRESH) {              /* 0..the screen's ceiling */
        int32_t top = alarm_ceiling(a);
        if (!top) return 0;
        int k = snprintf(out, cap, "0/%ld/%ld", (long)top, (long)alarm_step_value(a));
        return k > 0 ? (size_t)k : 0;
    }
    if (item == MI_ALARM_SIGN && !alarm_bipolar(a)) return 0;   /* none on these */
    if (item == MI_ALARM_STEP) {                /* the screen's own ladder */
        int cnt = alarm_nsteps(a);
        for (int i = 0; i < cnt; i++) {
            char t[24];
            uivalue_text_of(a, item, i, t, sizeof t);
            int k = snprintf(out + n, cap - n, "%s%s", i ? "/" : "", t);
            if (k < 0 || (size_t)k >= cap - n) break;
            n += (size_t)k;
        }
        return n;
    }
    if (u->type == UV_INT) {
        int step = (u->flags & UVF_STEP1) ? 1 : (u->press ? u->press : 1);
        int k = snprintf(out, cap, "%d/%d/%d", u->min, u->max, step);
        return k > 0 ? (size_t)k : 0;
    }
    if (u->type != UV_ENUM) return 0;
    for (int i = u->min; i <= u->max; i++) {
        char t[24];
        uivalue_text_of(a, item, i, t, sizeof t);
        int k = snprintf(out + n, cap - n, "%s%s", i > u->min ? "/" : "", t);
        if (k < 0 || (size_t)k >= cap - n) break;
        n += (size_t)k;
    }
    return n;
}

/* ---- the choices (the modal picker) ----------------------------------------- */

/* The order some rows are shown in, which is not the order of their values.
 * The speed's ladder runs ULO..HIGH (lib/app/menu.c), but the list is read
 * from HIGH down: the fastest speed first, as the speeds are read. The value
 * it holds does not change - only the order it is shown in - so nothing in
 * the settings record moves. */
static const uint8_t speed_shown[APP_NSPEED] = {
    APP_SPEED_HIGH, APP_SPEED_MID, APP_SPEED_LOW, APP_SPEED_VLO, APP_SPEED_ULO
};

/* A row with a list of choices: an enum, the theme, or a list of impedances.
 * A row with a number or a text has none, and the picker does not open for
 * it. */
int uivalue_choices(const app_t *a, int item)
{
    const uivalue_t *u = &uivalues[item];
    if (item == MI_ALARM_THRESH) return alarm_threshold_count(a);
    if (item == MI_ALARM_STEP) return alarm_nsteps(a);
    if (item == MI_ALARM_SIGN) return alarm_bipolar(a) ? u->ntab : 0;
    if (u->fmt == UVF_NAMES) return u->ntab;
    if (u->fmt == UVF_THEME) return APP_NTHEMES;
    if (u->fmt == UVF_OHM16) return u->ntab;         /* the dBm reference */
    return 0;
}

/* The value a choice stands for, and the choice a value is. */
int uivalue_choice_value(const app_t *a, int item, int i)
{
    if (item == MI_ALARM_THRESH) return (int)alarm_threshold_value_at(a, i);
    if (item == MI_SPEED) return (i >= 0 && i < APP_NSPEED) ? speed_shown[i] : 0;
    return i;
}

int uivalue_choice_index(const app_t *a, int item, int value)
{
    if (item == MI_ALARM_THRESH) return alarm_threshold_index_of(a, (int32_t)value);
    if (item == MI_SPEED) {
        for (int i = 0; i < APP_NSPEED; i++) if (speed_shown[i] == value) return i;
        return 0;
    }
    return value;
}

const char *uivalue_label(int item)
{
    return (item >= 0 && item < MI_COUNT) ? menu_labels[item] : "";
}
