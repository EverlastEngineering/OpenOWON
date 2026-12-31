/* The settings: one description of each, read by every screen.
 *
 * Before this, the same forty-odd settings were written out four times: the
 * Utility menu drew them (menu_value), the Utility menu changed them
 * (menu_adjust), and SCPI read and wrote them (setreg_get, setreg_set) -
 * about 3,000 bytes of switch statements, with the same knowledge repeated
 * in four places.
 *
 * Now each setting is described once, in a table (uivalue.c): where its
 * value lives, its range, how it prints, and how a press changes it. The
 * Utility menu, the per-function menus (the panel framework) and SCPI all
 * read that table, so a new setting is a table row and no code at all.
 *
 * A setting whose value needs real behaviour - the beeper's envelope, the
 * speed's own order, the read-only texts from the board - keeps a small
 * function. Those are the exception, and there are few of them.
 */
#ifndef APP_UIVALUE_H
#define APP_UIVALUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "menu.h"

struct app;

/* What a setting holds. The same kinds the SCPI registry reports (B bool,
 * E enum, I int, T read-only text, A action). */
typedef enum { UV_BOOL = 0, UV_ENUM, UV_INT, UV_TEXT, UV_ACTION } uv_type_t;

/* How a value is printed. */
typedef enum {
    UVF_NAMES = 0,   /* a name out of the row's list */
    UVF_NUMS16,      /* a number out of the row's list */
    UVF_NUMS32,      /* a number out of the row's list */
    UVF_SUFFIX,      /* a number with a suffix: the row's tab is the suffix
                       * ("%", " ms", " Hz", " \xCE\xA9") */
    UVF_PCTOFF,      /* a percentage, or OFF at zero */
    UVF_PCTSIGN,     /* a signed percentage, or OFF at zero */
    UVF_OHM16,       /* ohms, out of the row's list */
    UVF_DEC1_V,      /* tenths of a volt */
    UVF_DEC1_C,      /* tenths of a degree, signed */
    UVF_DEC2_OHM,    /* milliohms */
    UVF_DEC2_DBM,    /* hundredths of a dBm */
    UVF_THEME,       /* the theme's name */
    UVF_MIN16,       /* seconds out of the row's list, in minutes */
    UVF_MIN8,        /* minutes out of the row's list */
    UVF_CONST,       /* the row's own fixed text */
    UVF_SPECIAL      /* the row's own function */
} uv_fmt_t;

/* How a press changes the value. */
typedef enum {
    UVM_NONE = 0,    /* read-only */
    UVM_CLAMP,       /* plus the step, clamped to the range */
    UVM_WRAP,        /* plus the step, round about */
    UVM_TOGGLE,      /* off, then on */
    UVM_SPECIAL      /* the row's own function */
} uv_mode_t;

/* A row's own bits. */
enum {
    UVF_SND    = 1 << 0,  /* the value lives in the sound settings */
    UVF_SNAP   = 1 << 1,  /* the value snaps to a multiple of the step */
    UVF_CUSTOM = 1 << 2,  /* a change makes the beeper's style CUSTOM */
    UVF_STYLE  = 1 << 3,  /* a change loads a beeper style */
    UVF_MIN10  = 1 << 4,  /* the value is off, or 10 and up */
    UVF_SOUND  = 1 << 5,  /* a change previews the sound */
    UVF_STEP1  = 1 << 6   /* SCPI reports a step of 1, not the press's */
};

/* The rows that need real behaviour. Each is one case in one switch, in
 * uivalue.c - not a case in three. */
typedef enum {
    UVH_NONE = 0,
    UVH_MODEL,        /* the model's name, from the board */
    UVH_CLOCK,        /* the clock, from the board */
    UVH_SERIAL,       /* the serial number, masked */
    UVH_CAL,          /* the calibration's state; a press opens the page */
    UVH_BATTERY,      /* the cell's state, from the board */
    UVH_WIFI,         /* the front end's state; a press opens the page */
    UVH_POWER_OFF,    /* two presses to switch off */
    UVH_DEFAULTS,     /* two presses to load the defaults */
    UVH_SOUND,        /* the beeper's envelope (aux says which) */
    UVH_PITCH,        /* the beeper's pitch */
    UVH_THRESHOLD,    /* the continuity threshold's steps */
    UVH_SPEED,        /* the speed's own order */
    UVH_STYLE,        /* the beeper's style, CUSTOM last */
    UVH_ALARM_ARMED,  /* the threshold alarm: armed, per screen */
    UVH_ALARM_TH,     /* its threshold, in the screen's base unit */
    UVH_ALARM_STEP,   /* its increment index */
    UVH_ALARM_SIGN,   /* its sign, either side or positive only */
    UVH_ALARM_PWR     /* the armed state survives a power cycle */
} uv_hook_t;

/* One setting. Kept small: 42 rows of this are in the image, so every byte
 * here is 42 bytes there. */
typedef struct {
    const char *name;           /* the SCPI name, or NULL if it is not in the registry */
    const void *tab;            /* the names, the values or the suffix */
    uint16_t off;               /* where the value lives: an offset into app_t */
    uint16_t press;             /* the step a press takes (and the step SCPI reports) */
    int16_t min, max;           /* the range */
    /* The small fields are bit fields, so the row is four bytes shorter:
     * 41 rows of this are in the image, so every byte here is 41 there. */
    uint8_t type : 3;           /* uv_type_t */
    uint8_t mode : 3;           /* uv_mode_t */
    uint8_t fmt : 5;            /* uv_fmt_t */
    uint8_t flags : 7;          /* UVF_* */
    uint8_t width : 3;          /* the value's width: 1, 2 or 4 bytes */
    uint8_t sgn : 1;            /* the value is signed */
    uint8_t ntab;               /* the list's length */
    uint8_t aux;                /* the row's own argument */
    uint8_t item;               /* the menu item this row is */
    uint8_t hook;               /* uv_hook_t: the row's own behaviour */
} uivalue_t;

/* The settings, in the Utility menu's order (indexed by menu_item_t). */
extern const uivalue_t uivalues[MI_COUNT];

/* The value as a number, for SCPI. */
int uivalue_get(const struct app *a, int item);
/* The value's text, as the Utility menu shows it. */
void uivalue_text(const struct app *a, int item, char *out, size_t cap);
/* The text of one value of a row, for the choices list. */
void uivalue_text_of(const struct app *a, int item, int value, char *out, size_t cap);
/* Change the value by one press, as the Utility menu does. */
void uivalue_adjust(struct app *a, int item, int dir);
/* Set the value from a number, as SCPI does. 0, or -222 (out of range),
 * -221 (read-only). */
int uivalue_set(struct app *a, int item, int v);
/* The choices, for SCPI's options. */
size_t uivalue_options(const struct app *a, int item, char *out, size_t cap);
/* The choices of a row that has a list, for the modal picker: how many.
 * 0 when the row has no list (a number, a text). The name of a choice is
 * the text the row's own value would show (uivalue_text_of). */
int uivalue_choices(const struct app *a, int item);
/* The value a choice stands for, and the choice a value is. Most rows show
 * their values in order, so the two are the same number; a row may show
 * them in another order - the speed is shown from HIGH down - or have a
 * list that depends on the screen (the alarm's threshold grid) - and then
 * they are not, and the picker needs the map. */
int uivalue_choice_value(const struct app *a, int item, int i);
int uivalue_choice_index(const struct app *a, int item, int value);
/* The row's label, as the Utility menu shows it. */
const char *uivalue_label(int item);

#endif
