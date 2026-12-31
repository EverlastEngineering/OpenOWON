/* The panel framework: pages, rows, levels and the picker.
 *
 * The engine is generic, so the tests offer pages of their own (the table is
 * a pointer, panel.h) and drive them through the real keys: F5 opens a
 * page and goes back, F1/F2 pick a row, F3/F4 change it.
 */
#include <unity.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "panel.h"
#include "sim_board.h"
#include "meas.h"
#include "uivalue.h"

static app_t app;
static const panel_page_t *prod_pages;      /* the pages that ship */
static uint8_t prod_npages;
static const settings_field_t *prod_fields;
static uint8_t prod_nfields;

void setUp(void)
{
    sim_board_init(NULL);
    app_init(&app, sim_board_platform());
    prod_pages = panel_pages;
    prod_npages = panel_npages;
    prod_fields = panel_fields;
    prod_nfields = panel_nfields;
}
/* A test that offers pages of its own puts them back afterwards. */
void tearDown(void)
{
    panel_pages = prod_pages;
    panel_npages = prod_npages;
    panel_fields = prod_fields;
    panel_nfields = prod_nfields;
}

/* ---- pages of our own ------------------------------------------------------ */

static const panel_choice_t onoff[] = { { "OFF", 0 }, { "ON", 1 }, { NULL, 0 } };
static const panel_choice_t sizes[] = { { "SMALL", 0 }, { "MEDIUM", 1 }, { "LARGE", 2 }, { NULL, 0 } };
static const panel_choice_t levels[] = { { "1 mV", 1 }, { "10 mV", 10 }, { "100 mV", 100 }, { NULL, 0 } };

/* The test field descriptors: these stand in for the map's fields in
 * app_t.extra (use_test_pages clears the array so the alarm's defaults do
 * not collide with the low bits). */
enum { TF_ALARM, TF_SIZE, TF_LEVEL, TF_PICK, TF_PRESET, TF_NFIELDS };
static const settings_field_t test_fields[TF_NFIELDS] = {
    /* bit 0..10: OFF/ON, one per function */
    { .bit = 0,  .bits = 1, .stride = 1, .count = MEAS_NFUNC, .flags = SETTINGS_FIELD_PER_FN },
    /* bit 11..12: SIZE (0..2) */
    { .bit = 11, .bits = 2, .stride = 2, .count = 1, .flags = 0 },
    /* bit 13..19: LEVEL (0..100) */
    { .bit = 13, .bits = 7, .stride = 7, .count = 1, .flags = 0 },
    /* bit 20..21: PICK (0..2) */
    { .bit = 20, .bits = 2, .stride = 2, .count = 1, .flags = 0 },
    /* bit 22..28: PRESET (0..100) */
    { .bit = 22, .bits = 7, .stride = 7, .count = 1, .flags = 0 },
};

static int tf_get(int field, int elem)
{
    const settings_field_t *f = &test_fields[field];
    uint8_t idx = (f->flags & SETTINGS_FIELD_PER_FN) ? (uint8_t)app.fn : (uint8_t)elem;
    return (int)((f->flags & SETTINGS_FIELD_SIGNED)
                 ? settings_field_get_signed(app.extra, f, idx)
                 : (int32_t)settings_field_get(app.extra, f, idx));
}

static const panel_row_t rows_a[] = {
    { "ALARM", onoff, PANEL_CHOICE, 0, 0, 0, 0, 0, 0, TF_ALARM, 0 },
    { "SIZE", sizes, PANEL_CHOICE, 0, 0, 0, 0, 0, 0, TF_SIZE, 0 },
    { "LEVEL", NULL, PANEL_NUM, 0, 0, 100, 5, 0, 0, TF_LEVEL, 0 },
    { "MORE", NULL, PANEL_PAGE, 0, 0, 0, 0, 2, 0, 0, 0 },
};
static const panel_row_t rows_b[] = {
    { "BACK PAGE", NULL, PANEL_PAGE, 0, 0, 0, 0, 1, 0, 0, 0 },
};
static const panel_row_t rows_pick[] = {
    { "PICK", sizes, PANEL_CHOICE, 0, 0, 0, 0, 0, 0, TF_PICK, 0 },
};

static const panel_row_t rows_preset[] = {
    { "PRESET", levels, PANEL_NUM, 0, 0, 100, 5, 0, 0, TF_PRESET, 0 },
};

/* A page whose rows name Utility settings: the value, the text and the
 * step all come from the settings table (uivalue.h), so a setting on a
 * page costs a row and no code. */
static const panel_row_t rows_setting[] = {
    { NULL, NULL, PANEL_SETTING, MI_SPEED, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_BEEPER, 0, 0, 0, 0, 0, 0, 0 },
    { NULL, NULL, PANEL_SETTING, MI_THEME, 0, 0, 0, 0, 0, 0, 0 },
};

static const panel_page_t test_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_FULL },   /* 0: unused */
    { "TEST PAGE", rows_a, 4, MEAS_DCV, PANEL_NEED_NONE, PANEL_VIEW_FULL },
    { "SUB PAGE", rows_b, 1, PANEL_ANY, PANEL_NEED_NONE, PANEL_VIEW_FULL },
    { "PICK PAGE", rows_pick, 1, MEAS_CAP, PANEL_NEED_NONE, PANEL_VIEW_FULL },
    { "PRESET PAGE", rows_preset, 1, MEAS_CAP, PANEL_NEED_NONE, PANEL_VIEW_FULL },
    { "SETTINGS PAGE", rows_setting, 3, MEAS_CAP, PANEL_NEED_NONE, PANEL_VIEW_RAIL },
};

static void use_test_pages(void)
{
    panel_pages = test_pages;
    panel_npages = (uint8_t)(sizeof(test_pages) / sizeof(test_pages[0]));
    panel_fields = test_fields;
    panel_nfields = (uint8_t)TF_NFIELDS;
    memset(app.extra, 0, sizeof app.extra);   /* the test fields own the array */
}

/* ---- the engine ------------------------------------------------------------ */

static void test_a_page_opens_and_closes(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
    panel_open(&app, 1);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_stack[0]);
    panel_close(&app);
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

static void test_the_cursor_moves_and_wraps(void)
{
    use_test_pages();
    panel_open(&app, 1);
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_sel);
    panel_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_sel);
    panel_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_sel);
    panel_key(&app, KEY_UP);                       /* up from the first row: the last */
    TEST_ASSERT_EQUAL_UINT8(3, app.panel_sel);
}

/* A row with choices opens the modal when it is pressed, and the modal
 * moves the value as the cursor moves: the effect is seen at once. */
static void test_a_choice_row_opens_the_modal_and_the_modal_moves_the_value(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* ALARM: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(2, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 0, name, sizeof name);
    TEST_ASSERT_EQUAL_STRING("OFF", name);
    panel_key(&app, KEY_DOWN);                     /* ON */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));
    panel_key(&app, KEY_UP);                       /* back to OFF */
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_ALARM, 0));
    panel_key(&app, KEY_F5);                       /* the modal closes */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);   /* the page is still open */
}

static void test_the_arrows_step_a_choice_row_without_the_modal(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* RIGHT: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    panel_key(&app, KEY_DOWN);                     /* ON */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));
    panel_key(&app, KEY_F5);                       /* close the modal */
    panel_key(&app, KEY_F4);                       /* LEFT: one step back, OFF */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);    /* no modal */
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_ALARM, 0));
}

static void test_a_number_row_steps_and_stops_at_its_ends(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);                     /* LEVEL */
    panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(5, tf_get(TF_LEVEL, 0));
    panel_key(&app, KEY_F4);
    panel_key(&app, KEY_F4);
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_LEVEL, 0));   /* the bottom */
    for (int i = 0; i < 40; i++) panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(100, tf_get(TF_LEVEL, 0)); /* the top */
}

static void test_a_row_opens_a_page_and_f5_comes_back(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);                     /* MORE */
    panel_key(&app, KEY_F3);                       /* opens the sub-page */
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_level);
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_stack[1]);
    panel_key(&app, KEY_F5);                       /* back to the first level */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    panel_key(&app, KEY_F5);                       /* and out */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

static void test_a_row_with_presets_shows_them_in_the_modal(void)
{
    use_test_pages();
    app_select(&app, MEAS_CAP);
    panel_open(&app, 3);
    panel_key(&app, KEY_F3);                       /* the picker opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(3, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 0, name, sizeof name);
    TEST_ASSERT_EQUAL_STRING("SMALL", name);
    panel_key(&app, KEY_DOWN);                     /* MEDIUM */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_PICK, 0));
    panel_key(&app, KEY_F5);                       /* the picker closes */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);   /* the page is still open */
}

/* A row with a number and a list of presets: the modal picks the number. */
static void test_a_number_row_with_presets(void)
{
    use_test_pages();
    app_select(&app, MEAS_CAP);
    panel_open(&app, 4);
    panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT(3, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 2, name, sizeof name);
    TEST_ASSERT_EQUAL_STRING("100 mV", name);
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);                     /* 100 mV */
    TEST_ASSERT_EQUAL_INT16(100, tf_get(TF_PRESET, 0));
}

static void test_a_setting_is_the_functions_own(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* ALARM: the modal */
    panel_key(&app, KEY_DOWN);                     /* ON */
    panel_key(&app, KEY_F5);                       /* close it */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));
    app_select(&app, MEAS_CAP);
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_ALARM, 0));   /* and off in capacitance */
    app_select(&app, MEAS_DCV);
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));   /* still on */
}

static void test_another_key_closes_the_panel_and_is_handled(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    TEST_ASSERT_FALSE(panel_key(&app, KEY_V));     /* the volts key: not the panel's */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

/* ---- the pages that ship --------------------------------------------------- */

static void test_the_current_functions_have_a_page(void)
{
    app_select(&app, MEAS_DCI);
    TEST_ASSERT_EQUAL_UINT8(2, panel_page_for(&app));       /* "DC CURRENT" */
    app_select(&app, MEAS_ACI);
    TEST_ASSERT_EQUAL_UINT8(3, panel_page_for(&app));       /* "AC CURRENT" */
    app_select(&app, MEAS_DCV);
    TEST_ASSERT_EQUAL_UINT8(1, panel_page_for(&app));       /* the common page */
}

static void test_f5_opens_the_panel_and_the_input_row_picks_the_jack(void)
{
    app_select(&app, MEAS_DCI);
    int ri = app.range[MEAS_DCI];
    app_key(&app, KEY_F5);                         /* Options */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    app_key(&app, KEY_F1);                         /* INPUT: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    app_key(&app, KEY_F1);                         /* the same key: it cycles */
    TEST_ASSERT_TRUE(app.range[MEAS_DCI] != ri);   /* to the A jack */
    app_key(&app, KEY_F5);                         /* close the modal */
    app_key(&app, KEY_F5);                         /* back */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

/* An empty row is no key at all: the cursor steps over it, so the
 * highlight never sits on a softkey that is not drawn. */
static void test_the_cursor_steps_over_an_empty_row(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options: the common page */
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));   /* dBm REF */
    app_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_INT(1, panel_rail_cursor(&app));   /* ALARM */
    app_key(&app, KEY_DOWN);                       /* the blank row is no key */
    TEST_ASSERT_EQUAL_INT(4, panel_rail_cursor(&app));   /* BACK */
    app_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_INT(1, panel_rail_cursor(&app));
}

/* The rail: the rows are the softkeys, and the measurement stays on screen. */
static void test_the_rail_puts_the_rows_in_the_softkeys(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);                         /* Options */
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("INPUT", app.view.key_label[0]);
    TEST_ASSERT_EQUAL_STRING("SPEED", app.view.key_label[1]);
    TEST_ASSERT_EQUAL_STRING("THEME", app.view.key_label[2]);
    TEST_ASSERT_EQUAL_STRING("MORE", app.view.key_label[3]);
    TEST_ASSERT_EQUAL_STRING("BACK", app.view.key_label[4]);
    TEST_ASSERT_EQUAL_STRING("mA", app.view.key_value[0]);
    TEST_ASSERT_EQUAL_STRING("LOW", app.view.key_value[1]);
    TEST_ASSERT_EQUAL_STRING("stock", app.view.key_value[2]);
    TEST_ASSERT_EQUAL_STRING("1/2", app.view.key_value[3]);   /* the two Options rails */
    TEST_ASSERT_TRUE(app.view.key_sel & 1u);              /* the cursor is on it */
}

static void test_the_rail_keeps_the_measurement_on_screen(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);                         /* Options: a rail page */
    TEST_ASSERT_EQUAL_UINT8(PANEL_VIEW_RAIL, panel_view(&app));
    app_build_view(&app);
    TEST_ASSERT_TRUE(app.view.reading[0] != 0);           /* the reading is still there */
}

/* In a rail the softkeys are the rows, and the arrows are the cursor: they
 * move along the softkeys, so the row that LEFT and RIGHT change can be
 * chosen. */
static void test_the_arrows_move_the_cursor_in_a_rail(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));
    app_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_INT(1, panel_rail_cursor(&app));   /* SPEED */
    app_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));
    app_key(&app, KEY_UP);                         /* round to the last key */
    TEST_ASSERT_EQUAL_INT(4, panel_rail_cursor(&app));   /* BACK */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);   /* and the rail is still open */
}

/* The key that opened the modal cycles the choices when it is pressed
 * again, and the arrows cycle them too - round the ends. */
static void test_the_owner_key_cycles_and_the_arrows_wrap(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    panel_key(&app, KEY_F3);                       /* the same key: it cycles */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));   /* OFF -> ON */
    panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_ALARM, 0));   /* and on round */
    panel_key(&app, KEY_UP);                       /* back: it wraps to ON */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));
    panel_key(&app, KEY_DOWN);                     /* and on round again */
    TEST_ASSERT_EQUAL_INT16(0, tf_get(TF_ALARM, 0));
}

/* The Range key takes the highlighted choice and closes the modal. */
static void test_the_range_key_takes_the_choice_and_closes(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* the modal opens */
    panel_key(&app, KEY_DOWN);                     /* ON */
    panel_key(&app, KEY_LEFT);                     /* the Range key: take it */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);   /* the page is still open */
    TEST_ASSERT_EQUAL_INT16(1, tf_get(TF_ALARM, 0));
}

/* A row that names a setting shows the setting's own value and text, and
 * a press changes the setting itself - no hook, no case of its own. */
static void test_a_setting_row_shows_and_changes_the_setting(void)
{
    use_test_pages();
    app_select(&app, MEAS_CAP);
    panel_open(&app, 5);
    const char *label = NULL;
    char value[24];
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("SPEED", label);            /* the Utility menu's label */
    TEST_ASSERT_EQUAL_STRING("LOW", value);              /* the setting's own text */
    /* The Range key does what the row's own key does: it opens the modal
     * for the row under the cursor. */
    panel_key(&app, KEY_LEFT);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    /* and the arrows move in the modal, and the setting moves with them */
    panel_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_VLO, app.rate);   /* LOW -> VLO */
    panel_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_LOW, app.rate);    /* and back */
    panel_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_MID, app.rate);    /* LOW -> MID */
}

/* A setting with a list of choices opens the modal, like any other row. */
static void test_a_setting_row_opens_the_modal(void)
{
    use_test_pages();
    app_select(&app, MEAS_CAP);
    panel_open(&app, 5);
    panel_key(&app, KEY_F1);                     /* the speed row's own key */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(APP_NSPEED, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 0, name, sizeof name);
    TEST_ASSERT_EQUAL_STRING("HIGH", name);   /* the list is HIGH first */
    panel_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_VLO, app.rate);   /* the modal moves it: LOW -> VLO */
}


/* ---- the keys of the shipped pages ----------------------------------------- */

/* The modal belongs to the key that opened it: any other soft key closes
 * it, the way F5 does, and the value under the cursor does not move. */
static void test_another_soft_key_closes_the_modal(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options: the common page */
    app_key(&app, KEY_F2);                         /* BEEPER: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_pick);   /* the BEEPER row, + 1 */
    app_key(&app, KEY_F1);                         /* another key: it closes */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);    /* the modal is closed */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);   /* the page is still open */
    TEST_ASSERT_EQUAL_INT(1, app.beeper);          /* and the value did not move */
}

/* The key that opened the modal cycles the choices, as it always did. */
static void test_the_owner_key_still_cycles_the_modal(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F2);                         /* BEEPER: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_pick);
    app_key(&app, KEY_F2);                         /* the same key: it cycles */
    TEST_ASSERT_EQUAL_INT(0, app.beeper);          /* ON -> OFF */
}

/* The Range key does what the highlighted row's own key does: it opens the
 * modal for the row under the cursor. */
static void test_the_range_key_opens_the_modal_for_the_highlighted_row(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options: the common page */
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));   /* SPEED */
    app_key(&app, KEY_LEFT);                      /* the Range key */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);   /* the modal is open */
    TEST_ASSERT_EQUAL_INT(APP_NSPEED, panel_pick_count(&app));
}

/* With BACK under the cursor, the Range key carries out BACK, as F5 does. */
static void test_the_range_key_carries_out_back(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options: the common page */
    for (int i = 0; i < 4; i++) app_key(&app, KEY_DOWN);   /* the cursor to BACK */
    TEST_ASSERT_EQUAL_INT(4, panel_rail_cursor(&app));
    app_key(&app, KEY_LEFT);                      /* the Range key: back */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);  /* the panel is closed */
}

/* The speed's modal lists the speeds from HIGH down, and cycles in that
 * order. */
static void test_the_speed_modal_is_in_order(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F1);                         /* SPEED: the modal opens */
    TEST_ASSERT_EQUAL_INT(APP_NSPEED, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 0, name, sizeof name); TEST_ASSERT_EQUAL_STRING("HIGH", name);
    panel_pick_name(&app, 1, name, sizeof name); TEST_ASSERT_EQUAL_STRING("MID", name);
    panel_pick_name(&app, 2, name, sizeof name); TEST_ASSERT_EQUAL_STRING("LOW", name);
    panel_pick_name(&app, 3, name, sizeof name); TEST_ASSERT_EQUAL_STRING("VLO", name);
    panel_pick_name(&app, 4, name, sizeof name); TEST_ASSERT_EQUAL_STRING("ULO", name);
}

static void test_the_speed_modal_cycles_in_that_order(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F1);                         /* SPEED: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_LOW, app.rate);     /* the speed in use */
    app_key(&app, KEY_F1);                         /* the owner cycles */
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_VLO, app.rate);     /* LOW -> VLO */
    app_key(&app, KEY_F1);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_ULO, app.rate);     /* VLO -> ULO */
    app_key(&app, KEY_F1);
    TEST_ASSERT_EQUAL_UINT8(APP_SPEED_HIGH, app.rate);    /* and round to HIGH */
}

/* The dBm reference opens a modal with the impedances, like the rest. */
static void test_the_dbm_ref_row_opens_a_modal(void)
{
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options */
    app_key(&app, KEY_F4);                         /* MORE: the second level */
    app_key(&app, KEY_F1);                         /* dBm REF: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);   /* the dBm REF row, + 1 */
    TEST_ASSERT_EQUAL_INT(MEAS_NRREF, panel_pick_count(&app));
    char name[24];
    panel_pick_name(&app, 11, name, sizeof name);
    TEST_ASSERT_EQUAL_STRING("600 \xCE\xA9", name);
}

/* The dBm reference's modal shows every impedance: the box is given the
 * row's whole list, and the choice under the cursor is always in it. The
 * box used to be given the first twelve names only, so 800 to 8000 ohms
 * were never drawn - the value cycled round to them and the soft key showed
 * them, but the box did not. */
static void test_the_dbm_ref_modal_shows_every_choice(void)
{
    static rgb565_t got[SCR_W * SCR_H], want[SCR_W * SCR_H];
    static char namebuf[MEAS_NRREF][16];
    const char *names[MEAS_NRREF];
    const char *label = NULL;
    char value[24];
    fb_t fg, fw;

    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options */
    app_key(&app, KEY_F4);                         /* MORE: the second level */
    app_key(&app, KEY_F1);                         /* dBm REF: the modal opens */
    TEST_ASSERT_EQUAL_INT(MEAS_NRREF, panel_pick_count(&app));
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    for (int i = 0; i < MEAS_NRREF; i++) {
        panel_pick_name(&app, i, namebuf[i], sizeof namebuf[i]);
        names[i] = namebuf[i];
    }

    for (int i = 0; i < MEAS_NRREF; i++) {
        uivalue_set(&app, MI_DBM_REF, i);          /* the cursor on choice i */
        fb_init(&fg, got, SCR_W, SCR_H);
        fb_clear(&fg, theme_dark.bg);
        panel_draw_picker(&app, &fg, &theme_dark);
        fb_init(&fw, want, SCR_W, SCR_H);
        fb_clear(&fw, theme_dark.bg);
        screen_modal_pick(&fw, &theme_dark, label, names, MEAS_NRREF, i);
        char at[64];
        snprintf(at, sizeof at, "the box must show choice %d of %d", i + 1, MEAS_NRREF);
        TEST_ASSERT_EQUAL_MEMORY_MESSAGE(want, got, sizeof want, at);
    }
}

/* The dBm reference is the volts' business: the row is not offered on the
 * other screens, and BACK keeps its own key. The rows that remain compact
 * to the left, so ALARM takes F1 where dBm REF is not offered. */
static void test_the_dbm_ref_row_is_only_on_the_volts_screens(void)
{
    const char *label = NULL;
    char value[16];
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options */
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("dBm REF", label);
    app_key(&app, KEY_F5);                         /* back to the first level */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    app_key(&app, KEY_F5);                         /* back out of the page */
    app_select(&app, MEAS_CAP);
    app_key(&app, KEY_F5);                         /* Options */
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);      /* dBm REF is absent, no gap */
    TEST_ASSERT_FALSE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BACK", label);
}


/* ---- the alarm's own rail -------------------------------------------------- */

/* The common rail's second level overflows from the first: three shared
 * rows, MORE and BACK; the dBm reference and the alarm are on the second
 * level (the alarm's power-up preference lives in Utility, not here). */
static void test_the_more_rail_overflows_to_a_second_level(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("SPEED", app.view.key_label[0]);
    TEST_ASSERT_EQUAL_STRING("BEEPER", app.view.key_label[1]);
    TEST_ASSERT_EQUAL_STRING("THEME", app.view.key_label[2]);
    TEST_ASSERT_EQUAL_STRING("MORE", app.view.key_label[3]);
    TEST_ASSERT_EQUAL_STRING("1/2", app.view.key_value[3]);
    TEST_ASSERT_EQUAL_STRING("BACK", app.view.key_label[4]);
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("dBm REF", label);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_EQUAL_STRING("OFF", value);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 2, &label, value, sizeof value)); /* no AT PWR, no gap */
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value)); /* blank */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BACK", label);
    app_key(&app, KEY_F5);                         /* BACK to the first level */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    app_key(&app, KEY_F5);                         /* BACK out */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

/* The current functions' rail keeps the jack on F1 and moves the beeper to
 * its own second level. */
static void test_the_current_rail_overflows_to_its_second_level(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("INPUT", label);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 3, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("MORE", label);
    TEST_ASSERT_EQUAL_STRING("1/2", value);
    app_key(&app, KEY_F4);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BEEPER", label);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 2, &label, value, sizeof value)); /* no AT PWR, no gap */
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value));
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BACK", label);
}

/* The alarm row is only where the screen has an alarm: continuity and diode
 * have none (their alarm is a separate feature), and with dBm REF and ALARM
 * both absent the second level would be empty - so the Options page hides
 * MORE rather than opening an empty rail. */
static void test_the_alarm_row_is_only_on_screens_with_an_alarm(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_CONT);
    app_key(&app, KEY_F5);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value)); /* no MORE */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BACK", label);
    app_key(&app, KEY_F4);                         /* no MORE to open */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    panel_close(&app);
    app_select(&app, MEAS_DIODE);
    app_key(&app, KEY_F5);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value));
    panel_close(&app);
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 2, &label, value, sizeof value)); /* AT PWR is in Utility */
}

/* A rail never shows a ">" arrow or the last rail's number: the MORE row
 * counts the rails in its chain (1/2 for Options and its second level).
 * The alarm's rail is opened by the ALARM row and is not counted; only
 * the first level carries MORE. */
static void test_the_more_row_counts_the_options_pages(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 3, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("MORE", label);
    TEST_ASSERT_EQUAL_STRING("1/2", value);
    app_key(&app, KEY_F4);                         /* MORE: the second level */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("dBm REF", label);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_EQUAL_STRING("OFF", value);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value)); /* no second MORE */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("BACK", label);
    app_key(&app, KEY_F2);                         /* ALARM: its own rail */
    TEST_ASSERT_EQUAL_UINT8(3, app.panel_level);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 0, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_EQUAL_STRING("OFF", value);
    for (int i = 0; i < PANEL_RAIL_ROWS; i++) {
        if (panel_rail_row(&app, i, &label, value, sizeof value)) {
            TEST_ASSERT_TRUE(strcmp("MORE", label) != 0);
            TEST_ASSERT_TRUE(strcmp(">", value) != 0);
            TEST_ASSERT_TRUE(strcmp("2/2", value) != 0);
            TEST_ASSERT_TRUE(strcmp("3/3", value) != 0);
        }
    }
}

/* The Options rail's ALARM button says OFF when disarmed and its threshold
 * when armed; "±" in front when the alarm watches both signs. The alarm
 * rail's own ALARM row is the setting itself and says ON/OFF. */
static void test_the_options_alarm_button_shows_its_threshold_and_sign(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_DCV);
    alarm_set_threshold(&app, 4500);              /* 4.5 V */
    alarm_set_either_sign(&app, false);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);                        /* MORE: the second level */
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("ALARM", label);
    TEST_ASSERT_EQUAL_STRING("OFF", value);
    alarm_set_armed(&app, true);
    app_build_view(&app);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("4.5V", value);     /* positive only: no sign */
    alarm_set_either_sign(&app, true);
    app_build_view(&app);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 1, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("\xC2\xB1" "4.5V", value);
    app_key(&app, KEY_F2);                        /* ALARM: its own rail */
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("ON", app.view.key_value[0]);
    TEST_ASSERT_EQUAL_STRING("\xC2\xB1", app.view.key_value[3]);
}

/* The alarm's own rail: ALARM (armed), THRES (threshold), STEP, SIGN and
 * BACK; the threshold's modal lists 0 and every STEP up to the screen's
 * ceiling; the step row picks the increment from the screen's ladder. */
static void test_the_alarm_page_arms_and_sets_the_threshold(void)
{
    char value[24];
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);                         /* Options */
    app_key(&app, KEY_F4);                         /* MORE: the second level */
    app_key(&app, KEY_F2);                         /* ALARM: the alarm's rail */
    TEST_ASSERT_EQUAL_UINT8(3, app.panel_level);
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("ALARM", app.view.key_label[0]);
    TEST_ASSERT_EQUAL_STRING("THRES", app.view.key_label[1]);
    TEST_ASSERT_EQUAL_STRING("STEP", app.view.key_label[2]);
    TEST_ASSERT_EQUAL_STRING("SIGN", app.view.key_label[3]);
    TEST_ASSERT_EQUAL_STRING("BACK", app.view.key_label[4]);
    TEST_ASSERT_EQUAL_STRING("OFF", app.view.key_value[0]);
    TEST_ASSERT_EQUAL_STRING("5.0V", app.view.key_value[1]);
    TEST_ASSERT_EQUAL_STRING("1.0V", app.view.key_value[2]);
    TEST_ASSERT_EQUAL_STRING("+", app.view.key_value[3]);

    /* The alarm row's modal: OFF, ON; the owner key cycles it on. */
    app_key(&app, KEY_F1);
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(2, panel_pick_count(&app));
    app_key(&app, KEY_F1);
    TEST_ASSERT_TRUE(alarm_armed(&app));
    app_key(&app, KEY_LEFT);                       /* take it and close */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("ON", app.view.key_value[0]);     /* the rail's row is the switch */

    /* The threshold's modal: 0 to 1000 V in 1.0 V steps (1001 choices),
     * 5.0 V highlighted at index 5. */
    app_key(&app, KEY_F2);
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(1001, panel_pick_count(&app));
    panel_pick_name(&app, 0, value, sizeof value);    TEST_ASSERT_EQUAL_STRING("0", value);
    panel_pick_name(&app, 5, value, sizeof value);    TEST_ASSERT_EQUAL_STRING("5.0V", value);
    panel_pick_name(&app, 1000, value, sizeof value); TEST_ASSERT_EQUAL_STRING("1.0kV", value);
    app_key(&app, KEY_F2);                         /* the owner cycles: 5.0V -> 6.0V */
    TEST_ASSERT_EQUAL_INT32(6000, alarm_threshold(&app));
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("ON", app.view.key_value[0]);     /* still ON */
    TEST_ASSERT_EQUAL_STRING("6.0V", app.view.key_value[1]);   /* the THRES row follows */
    app_key(&app, KEY_F5);                         /* close the modal */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);

    /* The step's modal: the screen's ladder, the current step highlighted. */
    app_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_UINT8(3, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(6, panel_pick_count(&app));
    panel_pick_name(&app, 0, value, sizeof value); TEST_ASSERT_EQUAL_STRING("1mV", value);
    app_key(&app, KEY_F3);                         /* 1.0V -> 10.0V */
    TEST_ASSERT_EQUAL_INT(4, alarm_step_index(&app));
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("10.0V", app.view.key_value[2]);
    app_key(&app, KEY_F5);

    /* STEP 10 V widens the threshold grid: 0, 10 V, ... 1000 V, with the
     * off-grid 6.0 V kept between 0 and 10 V. Picking 0 disarms. */
    app_key(&app, KEY_F2);
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(102, panel_pick_count(&app));
    panel_pick_name(&app, 0, value, sizeof value); TEST_ASSERT_EQUAL_STRING("0", value);
    panel_pick_name(&app, 1, value, sizeof value); TEST_ASSERT_EQUAL_STRING("6.0V", value);
    panel_pick_name(&app, 2, value, sizeof value); TEST_ASSERT_EQUAL_STRING("10.0V", value);
    app_key(&app, KEY_UP);                         /* 6.0V -> 0 */
    TEST_ASSERT_EQUAL_INT32(0, alarm_threshold(&app));
    TEST_ASSERT_FALSE(alarm_armed(&app));
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("OFF", app.view.key_value[0]);   /* a zero threshold disarms */
    TEST_ASSERT_EQUAL_STRING("0", app.view.key_value[1]);
    app_key(&app, KEY_LEFT);                       /* take it and close */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);

    /* F5 goes back a level, from the alarm page to the second level. */
    app_key(&app, KEY_F5);
    TEST_ASSERT_EQUAL_UINT8(2, app.panel_level);
}

/* The cursor starts on the first real row of a rail, and the rail compacts:
 * outside volts dBm REF is absent, so ALARM sits on F1 (slot 0). Continuity's
 * Options has no second level at all, and its cursor starts on SPEED. */
static void test_the_cursor_starts_on_the_first_available_row(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_OHM2);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));   /* ALARM on F1, not a gap */
    panel_close(&app);

    app_select(&app, MEAS_FREQ);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);                         /* More: the second level */
    TEST_ASSERT_EQUAL_STRING("ALARM", panel_rail_row(&app, 0, &label, value, sizeof value) ? label : "");
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));   /* ALARM on F1, no gap */
    TEST_ASSERT_FALSE(panel_rail_row(&app, 1, &label, value, sizeof value)); /* no MORE page here */
    panel_close(&app);

    app_select(&app, MEAS_CONT);
    app_key(&app, KEY_F5);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));   /* SPEED */
    panel_close(&app);
}

/* The sign row is only on the screens that read negative, and its modal
 * cycles + and ±. */
static void test_the_alarm_sign_row(void)
{
    const char *label = NULL;
    char value[24];
    app_select(&app, MEAS_ACV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);
    app_key(&app, KEY_F2);
    TEST_ASSERT_FALSE(panel_rail_row(&app, 3, &label, value, sizeof value));
    TEST_ASSERT_TRUE(panel_rail_row(&app, 4, &label, value, sizeof value));
    panel_close(&app);
    app_select(&app, MEAS_DCV);
    app_key(&app, KEY_F5);
    app_key(&app, KEY_F4);
    app_key(&app, KEY_F2);
    TEST_ASSERT_TRUE(panel_rail_row(&app, 3, &label, value, sizeof value));
    TEST_ASSERT_EQUAL_STRING("SIGN", label);
    TEST_ASSERT_EQUAL_STRING("+", value);
    app_key(&app, KEY_F4);                         /* SIGN: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(4, app.panel_pick);
    TEST_ASSERT_EQUAL_INT(2, panel_pick_count(&app));
    app_key(&app, KEY_F4);                         /* + -> ± */
    TEST_ASSERT_TRUE(alarm_either_sign(&app));
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("\xC2\xB1", app.view.key_value[3]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_page_opens_and_closes);
    RUN_TEST(test_the_cursor_moves_and_wraps);
    RUN_TEST(test_a_choice_row_opens_the_modal_and_the_modal_moves_the_value);
    RUN_TEST(test_the_arrows_step_a_choice_row_without_the_modal);
    RUN_TEST(test_a_number_row_steps_and_stops_at_its_ends);
    RUN_TEST(test_a_row_opens_a_page_and_f5_comes_back);
    RUN_TEST(test_a_row_with_presets_shows_them_in_the_modal);
    RUN_TEST(test_a_number_row_with_presets);
    RUN_TEST(test_a_setting_is_the_functions_own);
    RUN_TEST(test_another_key_closes_the_panel_and_is_handled);
    RUN_TEST(test_the_current_functions_have_a_page);
    RUN_TEST(test_f5_opens_the_panel_and_the_input_row_picks_the_jack);
    RUN_TEST(test_the_cursor_steps_over_an_empty_row);
    RUN_TEST(test_the_rail_puts_the_rows_in_the_softkeys);
    RUN_TEST(test_the_rail_keeps_the_measurement_on_screen);
    RUN_TEST(test_the_arrows_move_the_cursor_in_a_rail);
    RUN_TEST(test_the_owner_key_cycles_and_the_arrows_wrap);
    RUN_TEST(test_the_range_key_takes_the_choice_and_closes);
    RUN_TEST(test_a_setting_row_shows_and_changes_the_setting);
    RUN_TEST(test_a_setting_row_opens_the_modal);
    RUN_TEST(test_another_soft_key_closes_the_modal);
    RUN_TEST(test_the_owner_key_still_cycles_the_modal);
    RUN_TEST(test_the_range_key_opens_the_modal_for_the_highlighted_row);
    RUN_TEST(test_the_range_key_carries_out_back);
    RUN_TEST(test_the_speed_modal_is_in_order);
    RUN_TEST(test_the_speed_modal_cycles_in_that_order);
    RUN_TEST(test_the_more_rail_overflows_to_a_second_level);
    RUN_TEST(test_the_current_rail_overflows_to_its_second_level);
    RUN_TEST(test_the_alarm_row_is_only_on_screens_with_an_alarm);
    RUN_TEST(test_the_cursor_starts_on_the_first_available_row);
    RUN_TEST(test_the_more_row_counts_the_options_pages);
    RUN_TEST(test_the_options_alarm_button_shows_its_threshold_and_sign);
    RUN_TEST(test_the_alarm_page_arms_and_sets_the_threshold);
    RUN_TEST(test_the_alarm_sign_row);
    RUN_TEST(test_the_dbm_ref_row_opens_a_modal);
    RUN_TEST(test_the_dbm_ref_modal_shows_every_choice);
    RUN_TEST(test_the_dbm_ref_row_is_only_on_the_volts_screens);
    return UNITY_END();
}
