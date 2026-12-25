/* The panel framework: pages, rows, levels and the picker.
 *
 * The engine is generic, so the tests offer pages of their own (the table is
 * a pointer, panel.h) and drive them through the real keys: F5 opens a
 * page and goes back, F1/F2 pick a row, F3/F4 change it.
 */
#include <unity.h>
#include <string.h>

#include "app.h"
#include "panel.h"
#include "sim_board.h"

static app_t app;
static const panel_page_t *prod_pages;      /* the pages that ship */
static uint8_t prod_npages;

void setUp(void)
{
    sim_board_init(NULL);
    app_init(&app, sim_board_platform());
    prod_pages = panel_pages;
    prod_npages = panel_npages;
}
/* A test that offers pages of its own puts them back afterwards. */
void tearDown(void)
{
    panel_pages = prod_pages;
    panel_npages = prod_npages;
}

/* ---- pages of our own ------------------------------------------------------ */

static const panel_choice_t onoff[] = { { "OFF", 0 }, { "ON", 1 }, { NULL, 0 } };
static const panel_choice_t sizes[] = { { "SMALL", 0 }, { "MEDIUM", 1 }, { "LARGE", 2 }, { NULL, 0 } };
static const panel_choice_t levels[] = { { "1 mV", 1 }, { "10 mV", 10 }, { "100 mV", 100 }, { NULL, 0 } };

static const panel_row_t rows_a[] = {
    { "ALARM", onoff, PANEL_CHOICE, 0, 0, 0, 0, 0 },
    { "SIZE", sizes, PANEL_CHOICE, 1, 0, 0, 0, 0 },
    { "LEVEL", NULL, PANEL_NUM, 2, 0, 100, 5, 0 },
    { "MORE", NULL, PANEL_PAGE, 0, 0, 0, 0, 2 },
};
static const panel_row_t rows_b[] = {
    { "BACK PAGE", NULL, PANEL_PAGE, 0, 0, 0, 0, 1 },
};
static const panel_row_t rows_pick[] = {
    { "PICK", sizes, PANEL_CHOICE, 3, 0, 0, 0, 0 },
};

static const panel_row_t rows_preset[] = {
    { "PRESET", levels, PANEL_NUM, 4, 0, 100, 5, 0 },
};

static const panel_page_t test_pages[] = {
    { "", NULL, 0, PANEL_ANY, PANEL_NEED_NONE },                /* 0: unused */
    { "TEST PAGE", rows_a, 4, MEAS_DCV, PANEL_NEED_NONE },
    { "SUB PAGE", rows_b, 1, PANEL_ANY, PANEL_NEED_NONE },
    { "PICK PAGE", rows_pick, 1, MEAS_CAP, PANEL_NEED_NONE },
    { "PRESET PAGE", rows_preset, 1, MEAS_CAP, PANEL_NEED_NONE },
};

static void use_test_pages(void)
{
    panel_pages = test_pages;
    panel_npages = (uint8_t)(sizeof(test_pages) / sizeof(test_pages[0]));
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
    TEST_ASSERT_EQUAL_STRING("OFF", panel_pick_name(&app, 0));
    panel_key(&app, KEY_DOWN);                     /* ON */
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);
    panel_key(&app, KEY_UP);                       /* back to OFF */
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_DCV][0]);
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
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);
    panel_key(&app, KEY_F5);                       /* close the modal */
    panel_key(&app, KEY_F4);                       /* LEFT: one step back, OFF */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_pick);    /* no modal */
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_DCV][0]);
}

static void test_a_number_row_steps_and_stops_at_its_ends(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);                     /* LEVEL */
    panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(5, app.pset[MEAS_DCV][2]);
    panel_key(&app, KEY_F4);
    panel_key(&app, KEY_F4);
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_DCV][2]);   /* the bottom */
    for (int i = 0; i < 40; i++) panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(100, app.pset[MEAS_DCV][2]); /* the top */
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
    TEST_ASSERT_EQUAL_STRING("SMALL", panel_pick_name(&app, 0));
    panel_key(&app, KEY_DOWN);                     /* MEDIUM */
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_CAP][3]);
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
    TEST_ASSERT_EQUAL_STRING("100 mV", panel_pick_name(&app, 2));
    panel_key(&app, KEY_DOWN);
    panel_key(&app, KEY_DOWN);                     /* 100 mV */
    TEST_ASSERT_EQUAL_INT16(100, app.pset[MEAS_CAP][4]);
}

static void test_a_setting_is_the_functions_own(void)
{
    use_test_pages();
    app_select(&app, MEAS_DCV);
    panel_open(&app, 1);
    panel_key(&app, KEY_F3);                       /* ALARM: the modal */
    panel_key(&app, KEY_DOWN);                     /* ON */
    panel_key(&app, KEY_F5);                       /* close it */
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);
    app_select(&app, MEAS_CAP);
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_CAP][0]);   /* and off in capacitance */
    app_select(&app, MEAS_DCV);
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);   /* still on */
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
    TEST_ASSERT_EQUAL_UINT8(1, panel_page_for(&app));       /* "DC CURRENT" */
    app_select(&app, MEAS_ACI);
    TEST_ASSERT_EQUAL_UINT8(2, panel_page_for(&app));       /* "AC CURRENT" */
    app_select(&app, MEAS_DCV);
    TEST_ASSERT_EQUAL_UINT8(PANEL_NONE, panel_page_for(&app));
}

static void test_f5_opens_the_panel_and_the_input_row_picks_the_jack(void)
{
    app_select(&app, MEAS_DCI);
    int ri = app.range[MEAS_DCI];
    app_key(&app, KEY_F5);                         /* MORE */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_level);
    app_key(&app, KEY_F1);                         /* INPUT: the modal opens */
    TEST_ASSERT_EQUAL_UINT8(1, app.panel_pick);
    app_key(&app, KEY_F2);                         /* the A jack */
    TEST_ASSERT_TRUE(app.range[MEAS_DCI] != ri);
    app_key(&app, KEY_F5);                         /* close the modal */
    app_key(&app, KEY_F5);                         /* back */
    TEST_ASSERT_EQUAL_UINT8(0, app.panel_level);
}

/* The rail: the rows are the softkeys, and the measurement stays on screen. */
static void test_the_rail_puts_the_rows_in_the_softkeys(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);                         /* MORE */
    app_build_view(&app);
    TEST_ASSERT_EQUAL_STRING("INPUT", app.view.key_label[0]);
    TEST_ASSERT_EQUAL_STRING("BACK", app.view.key_label[4]);
    TEST_ASSERT_EQUAL_STRING("", app.view.key_label[1]);   /* not yet: SPEED */
    TEST_ASSERT_EQUAL_STRING("", app.view.key_label[2]);   /* not yet: BEEPER */
    TEST_ASSERT_EQUAL_STRING("", app.view.key_label[3]);   /* not yet: THEME */
    TEST_ASSERT_EQUAL_STRING("mA", app.view.key_value[0]);
    TEST_ASSERT_TRUE(app.view.key_sel & 1u);              /* the cursor is on it */
}

static void test_the_rail_keeps_the_measurement_on_screen(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);                         /* MORE: a rail page */
    TEST_ASSERT_EQUAL_UINT8(PANEL_VIEW_RAIL, panel_view(&app));
    app_build_view(&app);
    TEST_ASSERT_TRUE(app.view.reading[0] != 0);           /* the reading is still there */
}

/* In a rail the softkeys are the way in: the arrows do nothing, so a row is
 * only ever chosen by its own key. */
static void test_the_arrows_do_nothing_in_a_rail(void)
{
    app_select(&app, MEAS_DCI);
    app_key(&app, KEY_F5);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));
    app_key(&app, KEY_DOWN);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));
    app_key(&app, KEY_UP);
    TEST_ASSERT_EQUAL_INT(0, panel_rail_cursor(&app));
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
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);   /* OFF -> ON */
    panel_key(&app, KEY_F3);
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_DCV][0]);   /* and on round */
    panel_key(&app, KEY_UP);                       /* back: it wraps to ON */
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);
    panel_key(&app, KEY_DOWN);                     /* and on round again */
    TEST_ASSERT_EQUAL_INT16(0, app.pset[MEAS_DCV][0]);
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
    TEST_ASSERT_EQUAL_INT16(1, app.pset[MEAS_DCV][0]);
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
    RUN_TEST(test_the_rail_puts_the_rows_in_the_softkeys);
    RUN_TEST(test_the_rail_keeps_the_measurement_on_screen);
    RUN_TEST(test_the_arrows_do_nothing_in_a_rail);
    RUN_TEST(test_the_owner_key_cycles_and_the_arrows_wrap);
    RUN_TEST(test_the_range_key_takes_the_choice_and_closes);
    return UNITY_END();
}
