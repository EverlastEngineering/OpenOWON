/* The threshold alarm: sounds when the reading passes a threshold the
 * user sets.
 *
 * The alarm watches the reading and sounds when it passes a threshold the
 * user sets. The threshold is a count in the screen's own base unit, so the
 * comparison is one multiply and one compare, and the screen's unit comes
 * from a table rather than from the code: every screen that has an alarm
 * is one row of alarm_screens[], and the rest of the alarm is the same for
 * all of them.
 *
 * The state is per screen, not per function: the two frequency screens (the
 * rate and the period) have thresholds of their own, and the two ohms
 * screens share one (they measure the same thing). The screen on show
 * picks the row; the record keeps them all.
 *
 * The user reaches it through the panel framework: the Options rail (F5)
 * has a More row whose page has ALARM, and that opens the alarm's own rail
 * (ALARM, THRES, STEP, SIGN, BACK). docs/ui-panel-framework.md has the
 * framework; the alarm's design is in docs/features.md.
 */
#ifndef APP_ALARM_H
#define APP_ALARM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "meas.h"

struct app;

/* The screens that have an alarm, in the order the record keeps them. */
enum {
    ALARM_DCV = 0,
    ALARM_ACV,
    ALARM_DCI,
    ALARM_ACI,
    ALARM_OHM,
    ALARM_CAP,
    ALARM_FREQ,
    ALARM_FREQ_PERIOD,
    ALARM_TEMP,
    ALARM_NSCREEN
};

/* The ladder: one table of decades of the screen's base unit. Each screen
 * uses a prefix of it. */
#define ALARM_DECADES 8

/* The alarm's hysteresis band, % of the threshold, and its limits: the band
 * is never so wide that the alarm could not stop. */
#define ALARM_BAND_PCT      1
#define ALARM_BAND_MIN      2       /* in the screen's base unit */
#define ALARM_BAND_MAX_PCT 25

/* A screen the alarm can watch. */
typedef struct {
    meas_fn_t fn;            /* the function the screen belongs to */
    uint8_t period;          /* the frequency screen in period mode */
    int32_t scale;           /* counts in the base unit per SI unit */
    uint8_t steps;           /* how many decades the ladder has here */
    uint8_t def_step;        /* the ladder index the step starts on */
    int32_t ceiling;         /* the largest threshold: the meter's top range */
    int32_t def_thresh;      /* the threshold before the user sets one */
    uint8_t bipolar;         /* the screen can read negative: the sign row */
    int32_t base_exp;        /* the base unit's SI exponent (-3 for mV) */
    int32_t max_exp;         /* the largest exponent the screen's symbol takes */
    uint8_t decimals;        /* 1: always one decimal (the temperature) */
    const char *si_unit;     /* the SI symbol ("V"); the prefix table goes in front */
} alarm_screen_t;

/* The screens that have an alarm. */
extern const alarm_screen_t alarm_screens[ALARM_NSCREEN];

/* The screen the meter is on: its row in the table, or -1 when it has no
 * alarm (continuity and diode). */
int alarm_index(const struct app *a);
const alarm_screen_t *alarm_screen(int i);
bool alarm_has(const struct app *a);
bool alarm_bipolar(const struct app *a);
int32_t alarm_ceiling(const struct app *a);
int alarm_nsteps(const struct app *a);

/* The threshold's choices: 0 and every STEP up to the screen's ceiling
 * (plus the ceiling itself when STEP does not divide it), with the current
 * threshold inserted when it is off the grid. The box lists them; picking
 * one sets the threshold. */
int alarm_threshold_count(const struct app *a);
int32_t alarm_threshold_value_at(const struct app *a, int i);
int alarm_threshold_index_of(const struct app *a, int32_t value);

/* The alarm's state, for the screen on show. */
bool alarm_armed(const struct app *a);
void alarm_set_armed(struct app *a, bool on);
int32_t alarm_threshold(const struct app *a);
void alarm_set_threshold(struct app *a, int32_t count);
int alarm_step_index(const struct app *a);
void alarm_set_step_index(struct app *a, int idx);
bool alarm_either_sign(const struct app *a);
void alarm_set_either_sign(struct app *a, bool either);

/* The same, for any screen (the record, the settings by name). */
bool alarm_armed_at(const struct app *a, int screen);
void alarm_set_armed_at(struct app *a, int screen, bool on);
int32_t alarm_threshold_at(const struct app *a, int screen);
void alarm_set_threshold_at(struct app *a, int screen, int32_t count);
int alarm_step_at(const struct app *a, int screen);
void alarm_set_step_at(struct app *a, int screen, int idx);
bool alarm_either_sign_at(const struct app *a, int screen);
void alarm_set_either_sign_at(struct app *a, int screen, bool either);

/* The increment: the count the threshold moves by, a decade of the screen's
 * base unit. */
int32_t alarm_step_value(const struct app *a);

/* The threshold's text, in the screen's unit ("12mV", "5.0V"). */
void alarm_threshold_text(const struct app *a, char *out, size_t cap);
/* The text of any count in the screen's unit (the ladder's entries, the
 * ceiling, and the threshold itself all use it). */
void alarm_count_text(const struct app *a, int32_t count, char *out, size_t cap);
/* The ladder's text, one entry ("1 mV", "10 V"). */
void alarm_step_text(const struct app *a, int idx, char *out, size_t cap);

/* The alarm: is the reading over the threshold? The latch holds the tone
 * until the reading is a band below, so a reading on the threshold does
 * not stutter. */
bool alarm_over(struct app *a);

/* The alarm's sound: it owns the beeper's gate while it is sounding. */
void alarm_sound(struct app *a);

/* The alarm's defaults, per screen. */
void alarm_defaults(struct app *a);

/* Validate the alarm fields after a settings record is applied (malformed
 * thresholds fall back to defaults; a zero threshold disarms; power-up off
 * disarms for this boot). */
void alarm_validate(struct app *a);

/* The power-up preference (the armed state survives a power cycle). */
bool alarm_powerup_get(const struct app *a);
void alarm_powerup_set(struct app *a, bool on);

#endif
