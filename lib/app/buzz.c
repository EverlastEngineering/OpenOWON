/* Buzz: the threshold alarm (B64). See buzz.h. */
#include "buzz.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "readout.h"
#include "sound.h"

/* Not time-critical: size over speed (the meter build is -O2, and the image
 * must fit 18 bootloader packs; linker/app.ld). */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize ("Os")
#endif

/* The screens the alarm can watch: one row each (docs/logs/0038a, section 1).
 *
 * fn,          per  scale,      steps, ceiling,    default,  bip, base, max, dec, the symbol
 */
const buzz_screen_t buzz_screens[BUZZ_NSCREEN] = {
    { MEAS_DCV,  0, 1000,       6, 1000000,   5000,    1, -3,  3, 0, "V" },
    { MEAS_ACV,  0, 1000,       6,  750000,   5000,    0, -3,  3, 0, "V" },
    { MEAS_DCI,  0, 1000000,    7, 10000000,  5000,    1, -6,  0, 0, "A" },
    { MEAS_ACI,  0, 1000000,    7, 10000000,  5000,    0, -6,  0, 0, "A" },
    { MEAS_OHM2, 0, 1,          8, 50000000,   500,    0,  0,  6, 0, "Ohm" },
    { MEAS_CAP,  0, 1000000000, 8, 50000000,  5000,    0, -9, -3, 0, "F" },
    { MEAS_FREQ, 0, 1,          7, 10000000,  1000,    0,  0,  6, 0, "Hz" },
    { MEAS_FREQ, 1, 1000000,    8, 100000000, 100000,  0, -6,  0, 0, "s" },
    { MEAS_TEMP, 0, 10,         5,    13700,  1000,    1,  0,  0, 1, "\xC2\xB0" "C" },
};

/* The screen the meter is on. The ohms screens share one (they measure the
 * same thing); the frequency screen has two (the rate and the period). */
int buzz_index(const app_t *a)
{
    switch (a->fn) {
    case MEAS_DCV:  return BUZZ_DCV;
    case MEAS_ACV:  return BUZZ_ACV;
    case MEAS_DCI:  return BUZZ_DCI;
    case MEAS_ACI:  return BUZZ_ACI;
    case MEAS_OHM2:
    case MEAS_OHM4: return BUZZ_OHM;
    case MEAS_CAP:  return BUZZ_CAP;
    case MEAS_FREQ: return a->period ? BUZZ_FREQ_PERIOD : BUZZ_FREQ;
    case MEAS_TEMP: return BUZZ_TEMP;
    default:        return -1;               /* continuity and diode */
    }
}

const buzz_screen_t *buzz_screen(int i)
{
    return (i >= 0 && i < BUZZ_NSCREEN) ? &buzz_screens[i] : NULL;
}

bool buzz_has_alarm(const app_t *a)
{
    return buzz_index(a) >= 0;
}

bool buzz_bipolar(const app_t *a)
{
    int i = buzz_index(a);
    return i >= 0 && buzz_screens[i].bipolar;
}

/* ---- the state ------------------------------------------------------------- */

bool buzz_armed_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return false;
    return (a->buzz_armed_bits >> screen) & 1u;
}

void buzz_set_armed_at(app_t *a, int screen, bool on)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return;
    if (on && !a->buzz_th[screen]) return;      /* no threshold: nothing to sound */
    if (on) a->buzz_armed_bits |= (uint16_t)(1u << screen);
    else   a->buzz_armed_bits &= (uint16_t)~(1u << screen);
}

int32_t buzz_threshold_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return 0;
    return a->buzz_th[screen];
}

void buzz_set_threshold_at(app_t *a, int screen, int32_t count)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return;
    const buzz_screen_t *s = &buzz_screens[screen];
    if (count < 0) count = 0;
    if (count > s->ceiling) count = s->ceiling;
    a->buzz_th[screen] = count;
    if (!count) buzz_set_armed_at(a, screen, false);   /* no threshold: no alarm */
}

int buzz_step_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return 0;
    return a->buzz_step[screen];
}

void buzz_set_step_at(app_t *a, int screen, int idx)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return;
    if (idx < 0) idx = 0;
    if (idx >= buzz_screens[screen].steps) idx = buzz_screens[screen].steps - 1;
    a->buzz_step[screen] = (uint8_t)idx;
}

bool buzz_sign_at(const app_t *a, int screen)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return false;
    return (a->buzz_sign_bits >> screen) & 1u;
}

void buzz_set_sign_at(app_t *a, int screen, bool either)
{
    if (screen < 0 || screen >= BUZZ_NSCREEN) return;
    if (either) a->buzz_sign_bits |= (uint8_t)(1u << screen);
    else        a->buzz_sign_bits &= (uint8_t)~(1u << screen);
}

/* The screen on show. */
bool buzz_armed(const app_t *a)       { return buzz_armed_at(a, buzz_index(a)); }
int32_t buzz_threshold(const app_t *a) { return buzz_threshold_at(a, buzz_index(a)); }
int buzz_step_index(const app_t *a)   { return buzz_step_at(a, buzz_index(a)); }
bool buzz_either_sign(const app_t *a) { return buzz_sign_at(a, buzz_index(a)); }

void buzz_set_armed(app_t *a, bool on)      { buzz_set_armed_at(a, buzz_index(a), on); }
void buzz_set_threshold(app_t *a, int32_t c){ buzz_set_threshold_at(a, buzz_index(a), c); }
void buzz_set_step_index(app_t *a, int idx) { buzz_set_step_at(a, buzz_index(a), idx); }
void buzz_set_either_sign(app_t *a, bool e) { buzz_set_sign_at(a, buzz_index(a), e); }

/* The increment: a decade of the screen's base unit. */
int32_t buzz_step_value(const app_t *a)
{
    int i = buzz_index(a);
    if (i < 0) return 1;
    int idx = a->buzz_step[i];
    if (idx < 0) idx = 0;
    if (idx >= BUZZ_DECADES) idx = BUZZ_DECADES - 1;
    int32_t v = 1;
    for (int k = 0; k < idx; k++) v *= 10;
    return v;
}

/* ---- the text -------------------------------------------------------------- */

/* The count in the screen's unit, as the screen shows it. The SI prefix
 * comes from readout.c's own table, so the threshold and the big digits
 * cannot disagree about what "4.7k" means (docs/logs/0038a, section 3). */
/* Ten to a power, without the library (the image is tight: libm's pow() is
 * a kilobyte and this is the only place that needs it). */
static double pow10(int e)
{
    double v = 1.0;
    if (e > 0) for (int i = 0; i < e; i++) v *= 10.0;
    else for (int i = 0; i < -e; i++) v /= 10.0;
    return v;
}

static void count_text(const buzz_screen_t *s, int32_t count, char *out, size_t cap)
{
    out[0] = 0;
    if (!s || count <= 0) { snprintf(out, cap, "0"); return; }
    double si = (double)count / (double)s->scale;
    /* The exponent, quantised to the prefixes the table has (n, u, m, k, M)
     * and never finer than the screen's own base unit. */
    static const double div_tab[6] = { 1e-9, 1e-6, 1e-3, 1.0, 1e3, 1e6 };
    double a = (si < 0.0) ? -si : si;
    int e = 0;
    while (e < 5 && a >= div_tab[e + 1]) e++;       /* the prefix that fits */
    int exp = -9 + 3 * e;
    double div = div_tab[e];
    if (exp < s->base_exp) { exp = s->base_exp; div = pow10(exp); }
    if (exp > s->max_exp) { exp = s->max_exp; div = pow10(exp); }
    /* The value in the prefix's unit, and the decimals it needs. */
    double v = si / div;
    int dec = 0;
    for (dec = 0; dec < 6; dec++) {
        double t = v;
        for (int k = 0; k < dec; k++) t *= 10.0;
        double r = (double)(int32_t)(t + 0.5);
        if (r - t < 1e-6 || t - r < 1e-6) break;
    }
    if (exp != s->base_exp && dec < 1) dec = 1;   /* one decimal when the
                                                    * prefix is not the base */
    if (s->decimals && dec < 1) dec = 1;         /* the temperature always */
    snprintf(out, cap, "%.*f%s%s", dec, v, readout_prefix(exp), s->si_unit);
}

void buzz_threshold_text(const app_t *a, char *out, size_t cap)
{
    int i = buzz_index(a);
    count_text(i >= 0 ? &buzz_screens[i] : NULL, buzz_threshold_at(a, i), out, cap);
}

void buzz_count_text(const app_t *a, int32_t count, char *out, size_t cap)
{
    int i = buzz_index(a);
    count_text(i >= 0 ? &buzz_screens[i] : NULL, count, out, cap);
}

void buzz_step_text(const app_t *a, int idx, char *out, size_t cap)
{
    buzz_step_text_at(a, buzz_index(a), idx, out, cap);
}

void buzz_count_text_at(const app_t *a, int screen, int32_t count, char *out, size_t cap)
{
    count_text(buzz_screen(screen), count, out, cap);
}

void buzz_threshold_text_at(const app_t *a, int screen, char *out, size_t cap)
{
    buzz_count_text_at(a, screen, buzz_threshold_at(a, screen), out, cap);
}

void buzz_step_text_at(const app_t *a, int screen, int idx, char *out, size_t cap)
{
    const buzz_screen_t *s = buzz_screen(screen);
    if (!s) { out[0] = 0; return; }
    if (idx < 0) idx = 0;
    if (idx >= BUZZ_DECADES) idx = BUZZ_DECADES - 1;
    int32_t v = 1;
    for (int k = 0; k < idx; k++) v *= 10;
    count_text(s, v, out, cap);
}

/* ---- the alarm ------------------------------------------------------------- */

/* The alarm: the value on screen against the threshold, with a band of
 * hysteresis so it does not chatter on the boundary (docs/logs/0007). The
 * value is the filtered one, so this follows the digits. The latch holds
 * the tone until the reading is a band below, so a reading sitting on the
 * threshold does not stutter. */
bool buzz_over(app_t *a)
{
    int i = buzz_index(a);
    if (i < 0 || !a->have) { a->buzz_sounding = false; return false; }
    const buzz_screen_t *s = &buzz_screens[i];
    int32_t th = a->buzz_th[i];
    if (!buzz_armed_at(a, i) || !th) { a->buzz_sounding = false; return false; }

    /* The reading in the screen's own unit. The period screen shows the
     * reciprocal of the rate, so it compares the period (docs/logs/0038a,
     * section 4). */
    double v;
    if (s->period) v = (a->value != 0.0) ? 1.0 / a->value : 0.0;
    else          v = app_displayed(a);

    /* The sign row: on the bipolar screens the alarm trips on the positive
     * side only, unless the user asks for either sign. */
    if (v < 0.0 && !buzz_sign_at(a, i)) { a->buzz_sounding = false; return false; }

    /* The reading in the screen's base unit, rounded: the comparison is on
     * counts, so the boundary is the count (docs/logs/0038a, section 4). */
    double count = floor(fabs(v) * (double)s->scale + 0.5);
    double thd = (double)th;
    double band = thd * BUZZ_BAND_PCT / 100.0;
    if (band < BUZZ_BAND_MIN) band = BUZZ_BAND_MIN;
    /* The band is never wider than a quarter of the threshold: the alarm
     * must always be able to stop (docs/logs/0024). */
    double widest = thd * BUZZ_BAND_MAX_PCT / 100.0;
    if (band > widest) band = widest;
    if (a->buzz_sounding) {
        if (count < thd - band) a->buzz_sounding = false;
    } else if (count >= thd) {
        a->buzz_sounding = true;
    }
    return a->buzz_sounding;
}

/* The alarm's sound: it owns the beeper's gate while it is sounding, and
 * it stays quiet where a beep already means something (continuity). */
void buzz_alarm(struct app *a)
{
    if (a->fn == MEAS_CONT) { buzz_over(a); return; }   /* continuity owns the gate */
    bool want = a->beeper && buzz_has_alarm(a) && !a->dual && !a->power && buzz_over(a);
    if (want != a->beeping) sound_gate(&a->snd, want, a->p->millis());
    a->beeping = want;
}

/* The defaults: the threshold the plan gives, and an increment of the
 * screen's own (index 3: 1 V, 1 mA, 1 kOhm, 1 uF, 1 kHz, 1 ms, 1 C). The
 * alarm is off until the user arms it. */
void buzz_defaults(app_t *a)
{
    a->buzz_armed_bits = 0;
    a->buzz_sign_bits = 0;
    for (int i = 0; i < BUZZ_NSCREEN; i++) {
        a->buzz_th[i] = buzz_screens[i].def_thresh;
        a->buzz_step[i] = 3;
    }
}
