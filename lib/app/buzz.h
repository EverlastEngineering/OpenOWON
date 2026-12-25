/* Buzz: the threshold alarm (B64).
 *
 * The alarm watches the reading and sounds when it passes a threshold the
 * user sets. The threshold is a count in the screen's own base unit, so the
 * comparison is one multiply and one compare, and the screen's unit comes
 * from a table rather than from the code: every screen that has an alarm
 * is one row of buzz_screens[], and the rest of the alarm is the same for
 * all of them.
 *
 * The state is per screen, not per function: the two frequency screens (the
 * rate and the period) have thresholds of their own, and the two ohms
 * screens share one (they measure the same thing). The screen on show
 * picks the row; the record keeps them all.
 *
 * The user reaches it through the panel framework: the function's rail has
 * a BUZZ row, and that opens the alarm's own rail (BUZZ, THRES, STEP,
 * SIGN, BACK). docs/ui-panel-framework.md has the framework;
 * docs/logs/0038a-the-buzz-alarm-on-every-screen.md has the alarm's
 * design.
 */
#ifndef APP_BUZZ_H
#define APP_BUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "meas.h"

struct app;

/* The screens that have an alarm, in the order the record keeps them. */
enum {
    BUZZ_DCV = 0,
    BUZZ_ACV,
    BUZZ_DCI,
    BUZZ_ACI,
    BUZZ_OHM,
    BUZZ_CAP,
    BUZZ_FREQ,
    BUZZ_FREQ_PERIOD,
    BUZZ_TEMP,
    BUZZ_NSCREEN
};

/* The ladder: one table of decades of the screen's base unit. Each screen
 * uses a prefix of it. */
#define BUZZ_DECADES 8

/* The alarm's hysteresis band, % of the threshold, and its limits: the band
 * is never so wide that the alarm could not stop. */
#define BUZZ_BAND_PCT      1
#define BUZZ_BAND_MIN      2       /* in the screen's base unit */
#define BUZZ_BAND_MAX_PCT 25

/* A screen the alarm can watch. */
typedef struct {
    meas_fn_t fn;            /* the function the screen belongs to */
    uint8_t period;          /* the frequency screen in period mode */
    int32_t scale;           /* counts in the base unit per SI unit */
    uint8_t steps;           /* how many decades the ladder has here */
    int32_t ceiling;         /* the largest threshold: the meter's top range */
    int32_t def_thresh;      /* the threshold before the user sets one */
    uint8_t bipolar;         /* the screen can read negative: the sign row */
    int32_t base_exp;        /* the base unit's SI exponent (-3 for mV) */
    int32_t max_exp;         /* the largest exponent the screen's symbol takes */
    uint8_t decimals;        /* 1: always one decimal (the temperature) */
    const char *si_unit;     /* the SI symbol ("V"); the prefix table goes in front */
} buzz_screen_t;

/* The screens that have an alarm. */
extern const buzz_screen_t buzz_screens[BUZZ_NSCREEN];

/* The screen the meter is on: its row in the table, or -1 when it has no
 * alarm (continuity and diode). */
int buzz_index(const struct app *a);
const buzz_screen_t *buzz_screen(int i);
bool buzz_has_alarm(const struct app *a);
bool buzz_bipolar(const struct app *a);

/* The alarm's state, for the screen on show. */
bool buzz_armed(const struct app *a);
void buzz_set_armed(struct app *a, bool on);
int32_t buzz_threshold(const struct app *a);
void buzz_set_threshold(struct app *a, int32_t count);
int buzz_step_index(const struct app *a);
void buzz_set_step_index(struct app *a, int idx);
bool buzz_either_sign(const struct app *a);
void buzz_set_either_sign(struct app *a, bool either);

/* The same, for any screen (the settings by name). */
bool buzz_armed_at(const struct app *a, int screen);
void buzz_set_armed_at(struct app *a, int screen, bool on);
int32_t buzz_threshold_at(const struct app *a, int screen);
void buzz_set_threshold_at(struct app *a, int screen, int32_t count);
int buzz_step_at(const struct app *a, int screen);
void buzz_set_step_at(struct app *a, int screen, int idx);
bool buzz_sign_at(const struct app *a, int screen);
void buzz_set_sign_at(struct app *a, int screen, bool either);

/* The increment: the count the threshold moves by, a decade of the screen's
 * base unit. */
int32_t buzz_step_value(const struct app *a);

/* The threshold's text, in the screen's unit ("12mV", "5.0V"). */
void buzz_threshold_text(const struct app *a, char *out, size_t cap);
/* The text of any count in the screen's unit (the ladder's entries, the
 * ceiling, and the threshold itself all use it). */
void buzz_count_text(const struct app *a, int32_t count, char *out, size_t cap);
/* The same, for any screen (the settings by name). */
void buzz_threshold_text_at(const struct app *a, int screen, char *out, size_t cap);
void buzz_step_text_at(const struct app *a, int screen, int idx, char *out, size_t cap);
void buzz_count_text_at(const struct app *a, int screen, int32_t count, char *out, size_t cap);
/* The ladder's text, one entry ("1 mV", "10 V"). */
void buzz_step_text(const struct app *a, int idx, char *out, size_t cap);

/* The alarm: is the reading over the threshold? The latch holds the tone
 * until the reading is a band below, so a reading on the threshold does
 * not stutter. */
bool buzz_over(struct app *a);

/* The alarm's sound: it owns the beeper's gate while it is sounding. */
void buzz_alarm(struct app *a);

/* The alarm's defaults, per screen. */
void buzz_defaults(struct app *a);

#endif
