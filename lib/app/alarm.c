/* The threshold alarm. See alarm.h. */
#include "alarm.h"

#include <math.h>
#include <stdio.h>

#include "app.h"
#include "fmt.h"
#include "readout.h"
#include "sound.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit its packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

/* The screens the alarm can watch: one row each. The numbers are the
 * screen's own base unit (counts per SI unit), the ladder's length, the
 * meter's top range and the default threshold, in that unit. */
const alarm_screen_t alarm_screens[ALARM_NSCREEN] = {
    /* fn,        per  scale,       steps, dstep, ceiling,    default,  bip, base, max, dec, symbol */
    { MEAS_DCV,   0, 1000,         6, 3, 1000000,   5000,     1, -3,  3, 0, "V" },
    { MEAS_ACV,   0, 1000,         6, 3,  750000,   5000,     0, -3,  3, 0, "V" },
    { MEAS_DCI,   0, 1000000,      7, 3, 10000000,  5000,     1, -6,  0, 0, "A" },
    { MEAS_ACI,   0, 1000000,      7, 3, 10000000,  5000,     0, -6,  0, 0, "A" },
    { MEAS_OHM2,  0, 1,            8, 2, 50000000,  500,      0,  0,  6, 0, "Ohm" },
    { MEAS_CAP,   0, 1000000000,   8, 3, 50000000,  5000,     0, -9, -3, 0, "F" },
    { MEAS_FREQ,  0, 1,            7, 3, 10000000,  1000,     0,  0,  6, 0, "Hz" },
    { MEAS_FREQ,  1, 1000000,      8, 3, 100000000, 100000,   0, -6,  0, 0, "s" },
    { MEAS_TEMP,  0, 10,           5, 1, 13700,     1000,     1,  0,  0, 1, "\xC2\xB0" "C" },
};

/* The screen the meter is on. The ohms screens share one (they measure the
 * same thing); the frequency screen has two (the rate and the period). */
int alarm_index(const app_t *a)
{
    switch (a->fn) {
    case MEAS_DCV:  return ALARM_DCV;
    case MEAS_ACV:  return ALARM_ACV;
    case MEAS_DCI:  return ALARM_DCI;
    case MEAS_ACI:  return ALARM_ACI;
    case MEAS_OHM2:
    case MEAS_OHM4: return ALARM_OHM;
    case MEAS_CAP:  return ALARM_CAP;
    case MEAS_FREQ: return a->period ? ALARM_FREQ_PERIOD : ALARM_FREQ;
    case MEAS_TEMP: return ALARM_TEMP;
    default:        return -1;               /* continuity and diode */
    }
}

const alarm_screen_t *alarm_screen(int i)
{
    return (i >= 0 && i < ALARM_NSCREEN) ? &alarm_screens[i] : NULL;
}

bool alarm_has(const app_t *a)
{
    return alarm_index(a) >= 0;
}

bool alarm_bipolar(const app_t *a)
{
    int i = alarm_index(a);
    return i >= 0 && alarm_screens[i].bipolar;
}

int32_t alarm_ceiling(const app_t *a)
{
    int i = alarm_index(a);
    return i >= 0 ? alarm_screens[i].ceiling : 0;
}

int alarm_nsteps(const app_t *a)
{
    int i = alarm_index(a);
    return i >= 0 ? alarm_screens[i].steps : 0;
}

/* ---- the stored threshold ------------------------------------------------- */

/* The record stores each screen's threshold as a compact 16-bit decimal
 * float: 10-bit mantissa (0..999, 0 = no threshold) and a 4-bit exponent
 * (0..9), value = mantissa * 10^exponent counts.  It is still a count in
 * the screen's own base unit, just stored to about 3 significant digits. */
#define ALARM_TH_MANT_MASK  0x3FFu
#define ALARM_TH_EXP_SHIFT  10
#define ALARM_TH_MANT_MAX   999u
#define ALARM_TH_EXP_MAX    9u

static uint16_t alarm_th_raw(const app_t *a, int screen)
{
    return (uint16_t)settings_field_get(a->extra, &settings_fields[REC_FIELD_ALARM_TH],
                                        (uint8_t)screen);
}

static void alarm_th_raw_set(app_t *a, int screen, uint16_t raw)
{
    settings_field_set(a->extra, &settings_fields[REC_FIELD_ALARM_TH],
                       (uint8_t)screen, raw);
}

/* Count -> stored decimal float (rounded to the nearest 3 digits). */
static uint16_t alarm_th_encode(int32_t count)
{
    if (count <= 0) return 0;
    int32_t div = 1;
    int exp = 0;
    while (count / div >= 1000 && exp < (int)ALARM_TH_EXP_MAX) {
        div *= 10;
        exp++;
    }
    int32_t mant = (count + div / 2) / div;
    if (mant > (int32_t)ALARM_TH_MANT_MAX) {
        if (exp < (int)ALARM_TH_EXP_MAX) {
            div *= 10;
            exp++;
            mant = (count + div / 2) / div;
        }
        if (mant > (int32_t)ALARM_TH_MANT_MAX) mant = (int32_t)ALARM_TH_MANT_MAX;
    }
    return (uint16_t)((uint32_t)mant | ((uint32_t)exp << ALARM_TH_EXP_SHIFT));
}

/* Stored decimal float -> counts; -1 when the encoding is malformed. */
static int32_t alarm_th_decode(uint16_t raw)
{
    if (raw & 0xC000u) return -1;                 /* the two spare bits stay 0 */
    uint32_t mant = raw & ALARM_TH_MANT_MASK;
    uint32_t exp = (raw >> ALARM_TH_EXP_SHIFT) & 0xFu;
    if (!mant) return 0;
    if (mant > ALARM_TH_MANT_MAX || exp > ALARM_TH_EXP_MAX) return -1;
    int64_t v = (int64_t)mant;
    for (uint32_t i = 0; i < exp; i++) {
        v *= 10;
        if (v > 0x7FFFFFFFLL) return -1;
    }
    return (int32_t)v;
}

static uint16_t alarm_armed_bit(int screen)
{
    return (uint16_t)(REC_ALARM_ARMED_BIT + (uint16_t)screen * REC_ALARM_ARMED_STRIDE);
}

/* The sign bits cover only the screens that read negative (DCV, DCI and
 * temperature), in their order in alarm_screens[]. */
static int alarm_sign_slot(int screen)
{
    if (screen < 0 || screen >= ALARM_NSCREEN || !alarm_screens[screen].bipolar) return -1;
    int slot = 0;
    for (int i = 0; i < screen; i++) if (alarm_screens[i].bipolar) slot++;
    return slot < (int)REC_ALARM_SIGN_COUNT ? slot : -1;
}

static uint16_t alarm_sign_bit(int slot)
{
    return (uint16_t)(REC_ALARM_SIGN_BIT + (uint16_t)slot * REC_ALARM_SIGN_STRIDE);
}

bool alarm_powerup_get(const app_t *a)
{
    return settings_bit_get(a->extra, REC_ALARM_POWERUP_BIT);
}

void alarm_powerup_set(app_t *a, bool on)
{
    settings_bit_set(a->extra, REC_ALARM_POWERUP_BIT, on);
}

/* The threshold's choices: 0 and every multiple of STEP up to the ceiling,
 * plus the ceiling itself when STEP does not divide it. The current
 * threshold is inserted when it is not on that grid, so the box always
 * opens on the value the rail shows. */
static bool off_grid(const app_t *a, int i, int32_t *step_out, int32_t *cur_out)
{
    const alarm_screen_t *sc = &alarm_screens[i];
    int32_t step = alarm_step_value(a);
    if (step <= 0) step = 1;
    int32_t cur = alarm_threshold_at(a, i);
    if (step_out) *step_out = step;
    if (cur_out) *cur_out = cur;
    return cur > 0 && cur % step != 0 && cur != sc->ceiling;
}

int alarm_threshold_count(const app_t *a)
{
    int i = alarm_index(a);
    if (i < 0) return 0;
    const alarm_screen_t *sc = &alarm_screens[i];
    int32_t step = alarm_step_value(a);
    if (step <= 0) step = 1;
    int n = (int)(sc->ceiling / step) + 1;       /* 0, step, ... floor(ceiling) */
    if (sc->ceiling % step) n++;                 /* the ceiling as the last */
    if (off_grid(a, i, NULL, NULL)) n++;         /* the value as it is now */
    return n;
}

int32_t alarm_threshold_value_at(const app_t *a, int idx)
{
    int i = alarm_index(a);
    if (i < 0) return 0;
    const alarm_screen_t *sc = &alarm_screens[i];
    int32_t step;
    off_grid(a, i, &step, NULL);
    int has_ins = off_grid(a, i, NULL, NULL);
    int32_t cur = alarm_threshold_at(a, i);
    int ins = has_ins ? (int)(cur / step) + 1 : -1;
    int nbase = (int)(sc->ceiling / step) + 1;
    int count = alarm_threshold_count(a);
    if (idx < 0) idx = 0;
    if (idx >= count) idx = count - 1;
    if (has_ins && idx == ins) return cur;
    int j = idx;
    if (has_ins && idx > ins) j--;
    if (j < nbase) return (int32_t)j * step;
    return sc->ceiling;                           /* the ceiling, not on the grid */
}

int alarm_threshold_index_of(const app_t *a, int32_t value)
{
    int i = alarm_index(a);
    if (i < 0) return 0;
    const alarm_screen_t *sc = &alarm_screens[i];
    int32_t step;
    off_grid(a, i, &step, NULL);
    int has_ins = off_grid(a, i, NULL, NULL);
    int32_t cur = alarm_threshold_at(a, i);
    int ins = has_ins ? (int)(cur / step) + 1 : -1;
    if (has_ins && value == cur) return ins;
    int nbase = (int)(sc->ceiling / step) + 1;
    if (value >= 0 && value % step == 0) {
        int j = (int)(value / step);
        if (j < nbase) return j + (has_ins && j >= ins ? 1 : 0);
    }
    if (sc->ceiling % step && value == sc->ceiling) return nbase + (has_ins ? 1 : 0);
    return 0;
}

/* ---- the state ------------------------------------------------------------- */

bool alarm_armed_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return false;
    if (!settings_bit_get(a->extra, alarm_armed_bit(screen))) return false;
    return alarm_threshold_at(a, screen) != 0;   /* a corrupted armed bit cannot sound */
}

void alarm_set_armed_at(app_t *a, int screen, bool on)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return;
    if (on && !alarm_threshold_at(a, screen)) return;   /* no threshold: nothing to sound */
    settings_bit_set(a->extra, alarm_armed_bit(screen), on);
}

int32_t alarm_threshold_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return 0;
    int32_t v = alarm_th_decode(alarm_th_raw(a, screen));
    if (v < 0 || v > alarm_screens[screen].ceiling)
        return alarm_screens[screen].def_thresh;
    return v;
}

void alarm_set_threshold_at(app_t *a, int screen, int32_t count)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return;
    const alarm_screen_t *s = &alarm_screens[screen];
    if (count < 0) count = 0;
    if (count > s->ceiling) count = s->ceiling;
    alarm_th_raw_set(a, screen, alarm_th_encode(count));
    if (!count) alarm_set_armed_at(a, screen, false);   /* no threshold: no alarm */
}

int alarm_step_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return 0;
    return a->alarm_step[screen];
}

void alarm_set_step_at(app_t *a, int screen, int idx)
{
    if (screen < 0 || screen >= ALARM_NSCREEN) return;
    if (idx < 0) idx = 0;
    if (idx >= alarm_screens[screen].steps) idx = alarm_screens[screen].steps - 1;
    a->alarm_step[screen] = (uint8_t)idx;
}

bool alarm_either_sign_at(const app_t *a, int screen)
{
    int slot = alarm_sign_slot(screen);
    if (slot < 0) return false;
    return settings_bit_get(a->extra, alarm_sign_bit(slot));
}

void alarm_set_either_sign_at(app_t *a, int screen, bool either)
{
    int slot = alarm_sign_slot(screen);
    if (slot < 0) return;
    settings_bit_set(a->extra, alarm_sign_bit(slot), either);
}

/* The screen on show. */
bool alarm_armed(const app_t *a)         { return alarm_armed_at(a, alarm_index(a)); }
int32_t alarm_threshold(const app_t *a)  { return alarm_threshold_at(a, alarm_index(a)); }
int alarm_step_index(const app_t *a)     { return alarm_step_at(a, alarm_index(a)); }
bool alarm_either_sign(const app_t *a)   { return alarm_either_sign_at(a, alarm_index(a)); }

void alarm_set_armed(app_t *a, bool on)          { alarm_set_armed_at(a, alarm_index(a), on); }
void alarm_set_threshold(app_t *a, int32_t c)    { alarm_set_threshold_at(a, alarm_index(a), c); }
void alarm_set_step_index(app_t *a, int idx)     { alarm_set_step_at(a, alarm_index(a), idx); }
void alarm_set_either_sign(app_t *a, bool e)     { alarm_set_either_sign_at(a, alarm_index(a), e); }

/* The increment: a decade of the screen's base unit. */
int32_t alarm_step_value(const app_t *a)
{
    int i = alarm_index(a);
    if (i < 0) return 1;
    int idx = a->alarm_step[i];
    if (idx < 0) idx = 0;
    if (idx >= ALARM_DECADES) idx = ALARM_DECADES - 1;
    int32_t v = 1;
    for (int k = 0; k < idx; k++) v *= 10;
    return v;
}

/* ---- the text -------------------------------------------------------------- */

/* Ten to a power, without the library (libm's pow() is a kilobyte and this
 * is the only place that needs it). */
static double pow10i(int e)
{
    double v = 1.0;
    if (e > 0) for (int i = 0; i < e; i++) v *= 10.0;
    else for (int i = 0; i < -e; i++) v /= 10.0;
    return v;
}

/* The count in the screen's unit, as the screen shows it. The SI prefix
 * comes from readout.c's own table, so the threshold and the big digits
 * cannot disagree about what "4.7k" means. */
static void count_text(const alarm_screen_t *s, int32_t count, char *out, size_t cap)
{
    if (!out || !cap) return;
    out[0] = 0;
    if (!s || count <= 0) { snprintf(out, cap, "0"); return; }
    double si = (double)count / (double)s->scale;
    /* The exponent, quantised to the prefixes the table has (n, u, m, k, M)
     * and never finer than the screen's own base unit. */
    static const double div_tab[6] = { 1e-9, 1e-6, 1e-3, 1.0, 1e3, 1e6 };
    double a = fabs(si);
    int e = 0;
    while (e < 5 && a >= div_tab[e + 1]) e++;       /* the prefix that fits */
    int exp = -9 + 3 * e;
    double div = div_tab[e];
    if (exp < s->base_exp) { exp = s->base_exp; div = pow10i(exp); }
    if (exp > s->max_exp) { exp = s->max_exp; div = pow10i(exp); }
    /* The value in the prefix's unit, and the decimals it needs. */
    double v = si / div;
    int dec = 0;
    for (dec = 0; dec < 6; dec++) {
        double t = v;
        for (int k = 0; k < dec; k++) t *= 10.0;
        double r = floor(t + 0.5);
        if (r - t < 1e-6 || t - r < 1e-6) break;
    }
    if (exp != s->base_exp && dec < 1) dec = 1;   /* one decimal when the
                                                   * prefix is not the base */
    if (s->decimals && dec < 1) dec = 1;          /* the temperature always */
    char num[24];
    fmt_fixed(num, sizeof num, v, dec, -1);
    snprintf(out, cap, "%s%s%s", num, readout_prefix(exp), s->si_unit);
}

void alarm_threshold_text(const app_t *a, char *out, size_t cap)
{
    int i = alarm_index(a);
    count_text(i >= 0 ? &alarm_screens[i] : NULL, alarm_threshold_at(a, i), out, cap);
}

void alarm_count_text(const app_t *a, int32_t count, char *out, size_t cap)
{
    int i = alarm_index(a);
    count_text(i >= 0 ? &alarm_screens[i] : NULL, count, out, cap);
}

void alarm_step_text(const app_t *a, int idx, char *out, size_t cap)
{
    int i = alarm_index(a);
    const alarm_screen_t *s = alarm_screen(i);
    if (!out || !cap) return;
    out[0] = 0;
    if (!s) return;
    if (idx < 0) idx = 0;
    if (idx >= ALARM_DECADES) idx = ALARM_DECADES - 1;
    int32_t v = 1;
    for (int k = 0; k < idx; k++) v *= 10;
    count_text(s, v, out, cap);
}

/* ---- the alarm ------------------------------------------------------------- */

/* The alarm: the value on screen against the threshold, with a band of
 * hysteresis so it does not chatter on the boundary. The value is the
 * filtered one, so this follows the digits. The latch holds the tone until
 * the reading is a band below, so a reading sitting on the threshold does
 * not stutter. */
bool alarm_over(app_t *a)
{
    int i = alarm_index(a);
    if (i < 0 || !a->have || a->overload) { a->alarm_sounding = false; return false; }
    const alarm_screen_t *s = &alarm_screens[i];
    int32_t th = alarm_threshold_at(a, i);
    if (!alarm_armed_at(a, i) || !th) { a->alarm_sounding = false; return false; }

    /* The reading in the screen's own unit: REL applied, AC below the floor
     * suppressed (LOW), and the period screen's reciprocal. */
    double v = app_alarm_value(a);

    /* The sign row: on the bipolar screens the alarm trips on the positive
     * side only, unless the user asks for either sign. */
    if (v < 0.0 && !alarm_either_sign_at(a, i)) { a->alarm_sounding = false; return false; }

    /* The reading in the screen's base unit, rounded: the comparison is on
     * counts, so the boundary is the count. */
    double count = floor(fabs(v) * (double)s->scale + 0.5);
    double thd = (double)th;
    double band = thd * ALARM_BAND_PCT / 100.0;
    if (band < ALARM_BAND_MIN) band = ALARM_BAND_MIN;
    /* The band is never wider than a quarter of the threshold: the alarm
     * must always be able to stop. */
    double widest = thd * ALARM_BAND_MAX_PCT / 100.0;
    if (band > widest) band = widest;
    if (a->alarm_sounding) {
        if (count < thd - band) a->alarm_sounding = false;
    } else if (count >= thd) {
        a->alarm_sounding = true;
    }
    return a->alarm_sounding;
}

/* The alarm's sound: it owns the beeper's gate while it is sounding, and it
 * stays quiet where a beep already means something (continuity). It is not
 * gated by the BEEPER setting: turning the key beeps off must not silently
 * disarm the alarm. */
void alarm_sound(app_t *a)
{
    if (a->fn == MEAS_CONT) { alarm_over(a); return; }   /* continuity owns the gate */
    bool want = alarm_has(a) && !a->dual && !a->power && alarm_over(a);
    if (want != a->beeping) sound_gate(&a->snd, want, a->p->millis());
    a->beeping = want;
}

/* The defaults: the threshold the plan gives, and the screen's own starting
 * increment (1 V, 1 mA, 100 Ohm, 1 uF, 1 kHz, 1 ms, 1 C), which divides
 * that threshold. The alarm is off until the user arms it. */
void alarm_defaults(app_t *a)
{
    a->alarm_sounding = false;
    for (int i = 0; i < ALARM_NSCREEN; i++) {
        alarm_th_raw_set(a, i, alarm_th_encode(alarm_screens[i].def_thresh));
        settings_bit_set(a->extra, alarm_armed_bit(i), false);
        a->alarm_step[i] = alarm_screens[i].def_step;
    }
    for (int slot = 0; slot < (int)REC_ALARM_SIGN_COUNT; slot++)
        settings_bit_set(a->extra, alarm_sign_bit(slot), false);
    alarm_powerup_set(a, true);          /* the armed state comes back by default */
}

/* After a settings record is applied (or a factory reset): restore any
 * malformed or over-ceiling threshold to the screen's default, disarm a
 * screen whose threshold is zero, and honour the power-up preference.  The
 * shared record is copied raw, so this is the alarm's own validation. */
void alarm_validate(app_t *a)
{
    for (int i = 0; i < ALARM_NSCREEN; i++) {
        uint16_t raw = alarm_th_raw(a, i);
        int32_t v = alarm_th_decode(raw);
        if (v < 0 || v > alarm_screens[i].ceiling) {
            alarm_th_raw_set(a, i, alarm_th_encode(alarm_screens[i].def_thresh));
            v = alarm_screens[i].def_thresh;
            alarm_set_armed_at(a, i, false);   /* a corrupt threshold cannot be trusted armed */
        }
        if (!v) alarm_set_armed_at(a, i, false);
    }
    if (!alarm_powerup_get(a)) {
        for (int i = 0; i < ALARM_NSCREEN; i++)
            settings_bit_set(a->extra, alarm_armed_bit(i), false);
    }
    a->alarm_sounding = false;
}
