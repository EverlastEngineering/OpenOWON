#include <unity.h>
#include "ui.h"
#define STOCK_FONTS_RAW          /* the plain bitmaps, to check the run-length coded ones against */
#include "stock_fonts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "qrcodegen.h"
#include "label_font.h"
#include "boot_logo.h"

static rgb565_t buf[SCR_W * SCR_H];
static fb_t f;

void setUp(void)    { fb_init(&f, buf, SCR_W, SCR_H); }
void tearDown(void) {}

static void test_trace_is_fifo(void)
{
    trace_t t; trace_init(&t);
    for (int i = 0; i < 10; i++) trace_push(&t, (float)i);
    TEST_ASSERT_EQUAL_INT(10, t.n);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, trace_at(&t, 0));
    TEST_ASSERT_EQUAL_FLOAT(9.0f, trace_at(&t, 9));
}

static void test_trace_wraps_and_keeps_newest(void)
{
    trace_t t; trace_init(&t);
    for (int i = 0; i < TRACE_MAX + 50; i++) trace_push(&t, (float)i);
    TEST_ASSERT_EQUAL_INT(TRACE_MAX, t.n);
    TEST_ASSERT_EQUAL_FLOAT((float)(TRACE_MAX + 49), trace_at(&t, TRACE_MAX - 1));
    TEST_ASSERT_EQUAL_FLOAT(50.0f, trace_at(&t, 0));
}

static void test_trace_range_pads_and_handles_flat(void)
{
    trace_t t; trace_init(&t);
    for (int i = 0; i < 5; i++) trace_push(&t, 3.0f);   /* flat input */
    float lo, hi; trace_range(&t, &lo, &hi);
    TEST_ASSERT_TRUE(hi > lo);                           /* must not divide by zero */
    TEST_ASSERT_TRUE(lo < 3.0f && hi > 3.0f);
}

static void test_text_widths_add_up_and_grow_with_scale(void)
{
    TEST_ASSERT_EQUAL_INT(0, fb_text_w("", 1));
    TEST_ASSERT_EQUAL_INT(fb_text_w("A", 2) + fb_text_w("B", 2), fb_text_w("AB", 2));
    TEST_ASSERT_TRUE(fb_text_w("ABC", 1) < fb_text_w("ABC", 2));
    TEST_ASSERT_TRUE(fb_text_w("ABC", 2) < fb_text_w("ABC", 4));
    TEST_ASSERT_TRUE(fb_text_w("i", 2) < fb_text_w("W", 2));      /* proportional */
    TEST_ASSERT_TRUE(fb_text_h(1) < fb_text_h(2) && fb_text_h(2) < fb_text_h(4));
}

/* Units are spelled in ASCII below the UI (SCPI shares them); the screen
 * shows the symbols. A "u" inside a word stays a "u". */
static void test_unit_symbols_on_screen(void)
{
    TEST_ASSERT_EQUAL_INT(fb_text_w("k\xCE\xA9", 2), fb_text_w("kOhm", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("\xC2\xB5" "F", 2), fb_text_w("uF", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("5 \xC2\xB5" "A", 2), fb_text_w("5 uA", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("A", 2) + fb_text_w("u", 2) + fb_text_w("to", 2),
                          fb_text_w("Auto", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("O", 2) + fb_text_w("hms", 2), fb_text_w("Ohms", 2));
    TEST_ASSERT_EQUAL_INT(0, fb_text_missing("k\xCE\xA9 x", 2));     /* full ASCII at scale 2 */
    TEST_ASSERT_EQUAL_INT(1, fb_text_missing("x", 4));                /* the unit size is a subset */
}

/* Ink stays in the box fb_text_w and the font metrics claim, and edges are
 * blended (anti-aliased), not just on/off. */
/* Stock-style themes draw capital labels in Title Case; acronyms, units,
 * mixed-case words and single letters are left as they are. Width and
 * drawing agree because both go through the same transform. */
static void test_title_case_labels(void)
{
    ui_set_title_case(true);
    TEST_ASSERT_EQUAL_INT(fb_text_w("Auto 5 V", 2), fb_text_w("AUTO 5 V", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("Dim After", 2), fb_text_w("DIM AFTER", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("ACV", 2) + fb_text_w(" ", 2) + fb_text_w("DC", 2),
                          fb_text_w("ACV DC", 2));                 /* kept in capitals */
    TEST_ASSERT_EQUAL_INT(fb_text_w("dBm Reference", 2), fb_text_w("dBm REFERENCE", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("PT100 Leads", 2), fb_text_w("PT100 LEADS", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("A-Hold", 2), fb_text_w("A-HOLD", 2));
    TEST_ASSERT_EQUAL_INT(fb_text_w("k\xCE\xA9", 2), fb_text_w("kOhm", 2));   /* units still map */
    /* Words with a digit are model numbers and versions: kept (issue #4,
     * "Xdm1041" on the Model row). Width is per glyph, so compare with the
     * transform off. */
    ui_set_title_case(false);
    int caps = fb_text_w("XDM1041", 2), caps2 = fb_text_w("XDM1241-OPEN", 2);
    int open_caps = fb_text_w("OPEN", 2);
    ui_set_title_case(true);
    TEST_ASSERT_EQUAL_INT(caps, fb_text_w("XDM1041", 2));
    TEST_ASSERT_EQUAL_INT(caps2 - open_caps + fb_text_w("Open", 2),   /* the word after the dash still changes */
                          fb_text_w("XDM1241-OPEN", 2));
    ui_set_title_case(false);
    TEST_ASSERT_TRUE(fb_text_w("AUTO", 2) > fb_text_w("Auto", 2));
}

static void test_label_text_is_bounded_and_antialiased(void)
{
    fb_clear(&f, 0);
    const int x = 100, y = 100, s = 2;
    const char *txt = "Hg\xCE\xA9";
    fb_text(&f, x, y, txt, s, 0xFFFF);
    int partial = 0, full = 0;
    for (int j = 0; j < SCR_H; j++)
        for (int i = 0; i < SCR_W; i++) {
            rgb565_t p = buf[j * SCR_W + i];
            if (!p) continue;
            TEST_ASSERT_TRUE(i >= x - 2 && i < x + fb_text_w(txt, s) + 2);
            TEST_ASSERT_TRUE(j >= y - fb_text_h(s) / 2 && j < y + 2 * fb_text_h(s));
            if (p == 0xFFFF) full++; else partial++;
        }
    TEST_ASSERT_TRUE(full > 20);
    TEST_ASSERT_TRUE(partial > 10);
}

static int count_colour(rgb565_t c, int y)
{
    int n = 0;
    for (int i = 0; i < SCR_W; i++) n += buf[y * SCR_W + i] == c;
    return n;
}

/* B37: bar length tracks the fraction; past full scale it turns warn. */
static void test_bar_graph_draws_to_scale(void)
{
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, 10, 100, 300, 10, 0.5f, UI_BAR_LEFT);
    TEST_ASSERT_INT_WITHIN(1, 150, count_colour(theme_dark.accent, 105));
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, 10, 100, 300, 10, -0.5f, UI_BAR_CENTRE);  /* left of centre */
    TEST_ASSERT_INT_WITHIN(1, 75, count_colour(theme_dark.accent, 105));
    TEST_ASSERT_EQUAL_HEX16(theme_dark.accent, buf[105 * SCR_W + 10 + 150 - 10]);
    TEST_ASSERT_EQUAL_HEX16(0, buf[105 * SCR_W + 10 + 150 + 10]);
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, 10, 100, 300, 10, 1.05f, UI_BAR_LEFT); /* over range */
    TEST_ASSERT_INT_WITHIN(1, 300, count_colour(theme_dark.warn, 105));
    TEST_ASSERT_EQUAL_INT(11, count_colour(theme_dark.grid, 112));   /* 11 ticks */
}

/* Issue #38: BAR GRAPH CENTRE (and the unipolar bar it keeps for AC, ohms,
 * ...) draws exactly as the bar did before ON became full width: these are
 * the old drawing's hashes, captured before the change.
 *
 * The hash is of the *shape* - the pixels the bar covers - and not of
 * their colour: the bar is drawn in the theme's colours, and a theme may
 * change them (the current item's colour, the accent, is a theme's own
 * choice), and the bar's shape is what this test is about. */
static uint32_t bar_hash(float frac, int mode)
{
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, 12, 232, 364, 10, frac, mode);
    uint32_t h = 2166136261u;
    for (int y = 225; y < 256; y++)
        for (int x = 0; x < SCR_W; x++) {
            h ^= (buf[y * SCR_W + x] != 0) ? 1u : 0u;
            h *= 16777619u;
        }
    return h;
}

static void test_bar_centre_draws_as_before(void)
{
    static const float fr[] = { 0.0f, 0.5f, -0.5f, 0.2f, -0.2f, 1.0f, -1.0f, 1.1f, -1.1f, 0.03f };
    static const uint32_t gold[2][10] = {
        { 0x8a7f2691u, 0x4ff76c5du, 0x4ff76c5du, 0x11d44911u, 0x11d44911u,
          0x63e20a89u, 0x63e20a89u, 0x63e20a89u, 0x63e20a89u, 0xfab79c11u },   /* from the left */
        { 0xdcf8d691u, 0x37159011u, 0x93b1df11u, 0xc16d62f9u, 0x31535579u,
          0xf0e374bdu, 0xa2711c5du, 0xf0e374bdu, 0xa2711c5du, 0x870e2f11u },   /* zero in the middle */
    };
    static const ui_bar_mode_t mode[2] = { UI_BAR_LEFT, UI_BAR_CENTRE };
    for (int m = 0; m < 2; m++)
        for (unsigned i = 0; i < sizeof fr / sizeof fr[0]; i++)
            TEST_ASSERT_EQUAL_HEX32_MESSAGE(gold[m][i], bar_hash(fr[i], mode[m]), "drawn differently");
}

/* Issue #38 (EEVblog #390): BAR GRAPH ON, the bar's length is |reading| /
 * full scale over the whole track, either sign, and a minus sign in the
 * text ink at the left end says the reading is negative. -2.5 V and
 * +2.5 V on the 5 V range: half the track, from its left. */
static int count_in(rgb565_t c, int y, int x0, int x1)
{
    int n = 0;
    for (int x = x0; x < x1; x++) n += buf[y * SCR_W + x] == c;
    return n;
}

static void test_bar_on_full_width_either_sign(void)
{
    const int x = 12, y = 232, w = 364, h = 10, tx = x + UI_BAR_SIGN_W, tw = w - UI_BAR_SIGN_W;
    for (int sign = -1; sign <= 1; sign += 2) {
        fb_clear(&f, 0);
        ui_bar(&f, &theme_dark, x, y, w, h, sign * 0.5f, UI_BAR_SIGNED);
        TEST_ASSERT_INT_WITHIN(1, tw / 2, count_colour(theme_dark.accent, y + 5));   /* half the track */
        TEST_ASSERT_EQUAL_HEX16(theme_dark.accent, buf[(y + 5) * SCR_W + tx]);      /* from its left */
        TEST_ASSERT_EQUAL_HEX16(0, buf[(y + 5) * SCR_W + tx + tw / 2 + 2]);
        int minus = count_in(theme_dark.fg, y + h / 2, x, tx);                      /* the polarity marker */
        if (sign < 0) TEST_ASSERT_TRUE(minus >= 8);
        else TEST_ASSERT_EQUAL_INT(0, minus);
        TEST_ASSERT_EQUAL_INT(0, count_in(theme_dark.fg, y, x, tx));               /* a minus, not a block */
    }
    /* full scale either way: the whole track; past it, the warning colour */
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, x, y, w, h, -1.0f, UI_BAR_SIGNED);
    TEST_ASSERT_INT_WITHIN(1, tw, count_colour(theme_dark.accent, y + 5));
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, x, y, w, h, -1.05f, UI_BAR_SIGNED);
    TEST_ASSERT_INT_WITHIN(1, tw, count_colour(theme_dark.warn, y + 5));
    TEST_ASSERT_TRUE(count_in(theme_dark.fg, y + h / 2, x, tx) >= 8);
    fb_clear(&f, 0);
    ui_bar(&f, &theme_dark, x, y, w, h, 1.05f, UI_BAR_SIGNED);
    TEST_ASSERT_INT_WITHIN(1, tw, count_colour(theme_dark.warn, y + 5));
    /* ticks every 10% of the track, from its left */
    TEST_ASSERT_EQUAL_INT(11, count_colour(theme_dark.grid, y + h + 2));
    TEST_ASSERT_EQUAL_HEX16(theme_dark.grid, buf[(y + h + 2) * SCR_W + tx]);
    /* nothing outside the rectangle the app redraws on its own */
    for (int yy = 0; yy < SCR_H; yy++)
        for (int xx = 0; xx < SCR_W; xx++)
            if (buf[yy * SCR_W + xx] && (yy < y || yy >= y + h + UI_BAR_BELOW || xx < x || xx >= x + w))
                TEST_FAIL_MESSAGE("bar drew outside its rectangle");
}

static void test_clipping_does_not_corrupt_memory(void)
{
    fb_clear(&f, 0);
    fb_px(&f, -5, -5, 0xFFFF);
    fb_px(&f, 10000, 10000, 0xFFFF);
    fb_rect(&f, -20, -20, 10, 10, 0xFFFF);
    for (int i = 0; i < SCR_W * SCR_H; i++) TEST_ASSERT_EQUAL_HEX16(0, buf[i]);
}

static void test_screens_actually_paint(void)
{
    /* A screen that leaves the buffer uniform has drawn nothing. */
    trace_t t; trace_init(&t);
    for (int i = 0; i < 40; i++) trace_push(&t, (float)(i % 7));
    screen_plot(&f, &theme_dark, &t, "PLOT", false, "VDC", NULL, 0, NULL);
    int distinct = 0;
    rgb565_t first = buf[0];
    for (int i = 0; i < SCR_W * SCR_H; i++) if (buf[i] != first) { distinct = 1; break; }
    TEST_ASSERT_TRUE_MESSAGE(distinct, "plot screen painted nothing");
}

static void test_plot_fixed_scale_clips_to_the_box(void)
{
    /* A trace far outside a fixed scale must stay inside the graph box. */
    trace_t t; trace_init(&t);
    for (int i = 0; i < 40; i++) trace_push(&t, i % 2 ? 100.0f : -100.0f);
    const float fixed[2] = { -1.0f, 1.0f };
    screen_plot(&f, &theme_dark, &t, "PLOT", false, "VDC", NULL, 0, fixed);
    const int top = BAR_H + 8, bot = SCR_H - 8;      /* graph box, see screen_plot */
    for (int y = BAR_H; y < SCR_H; y++)
        for (int x = 0; x < SCR_W - RAIL_W; x++)
            if (buf[y * SCR_W + x] == theme_dark.trace)
                TEST_ASSERT_TRUE(y > top && y < bot);
}

static int rows_with(rgb565_t c, int x)
{
    int n = 0;
    for (int y = 0; y < SCR_H; y++) n += buf[y * SCR_W + x] == c;
    return n;
}

static void test_menu_keeps_selection_visible(void)
{
    const char *items[20], *vals[20];
    for (int i = 0; i < 20; i++) { items[i] = "ITEM"; vals[i] = "VAL"; }
    for (int sel = 0; sel < 20; sel += 19) {
        screen_menu(&f, &theme_dark, "MENU", items, vals, 20, sel, NULL, 0);
        TEST_ASSERT_EQUAL_INT_MESSAGE(26, rows_with(theme_dark.accent, 10), "selected row drawn once");
    }
    TEST_ASSERT_TRUE(screen_menu_rows() >= 8);
}

/* The modal picker draws six rows; a longer list scrolls, so the chosen
 * entry is always in the box (the theme list has eight). */
static void test_the_modal_picker_scrolls_a_long_list(void)
{
    const char *items[8] = { "ONE", "TWO", "THREE", "FOUR", "FIVE", "SIX", "SEVEN", "EIGHT" };
    for (int sel = 0; sel < 8; sel++) {
        fb_clear(&f, theme_dark.bg);
        screen_modal_pick(&f, &theme_dark, "PICK", items, 8, sel);
        /* the chosen row is drawn in the accent colour, once */
        /* The chosen row is highlighted in the accent colour. Before the
           fix it was not drawn at all for the entries past the sixth, so
           the user could not see which one was chosen. */
        TEST_ASSERT_TRUE_MESSAGE(rows_with(theme_dark.accent, 40) > 0, "the chosen row is drawn");
    }
}

/* Labels drawn in vertical strips (the reading's strips and digit cells,
 * issue #78) come out exactly as drawn whole: every glyph of every font, at
 * every strip position, so each glyph falls wholly outside, one pixel in
 * and across both edges. The A's show that a skipped glyph still advances. */
static void test_label_strips_match_whole(void)
{
    enum { W = 150, H = 60 };
    static rgb565_t whole[W * H], strip[W * H];
    static const lf_font_t *const fonts[] = { &lf_small, &lf_large, &lf_label, &lf_unit };
    static const int widths[] = { 1, 5, 46 };
    for (int scale = 1; scale <= 4; scale++)
        for (int k = 0; k < fonts[scale - 1]->n; k++) {
            unsigned cp = fonts[scale - 1]->g[k].cp;
            char s[8], at[80];
            if (cp < 0x80) snprintf(s, sizeof s, "A%cA", (char)cp);
            else snprintf(s, sizeof s, "A%c%cA", (char)(0xC0 | cp >> 6), (char)(0x80 | (cp & 63)));
            fb_t w;
            fb_init(&w, whole, W, H);
            for (int i = 0; i < W * H; i++) whole[i] = (rgb565_t)(i * 2654435761u >> 16);   /* blended over */
            fb_text(&w, 10, 15, s, scale, 0xFFFF);
            for (unsigned n = 0; n < sizeof widths / sizeof widths[0]; n++)
                for (int x0 = 0, sw = widths[n]; x0 + sw <= W; x0++) {
                    fb_t b;
                    fb_init_band(&b, strip, sw, H, x0, 0);
                    for (int r = 0; r < H; r++)
                        for (int i = 0; i < sw; i++)
                            strip[r * sw + i] = (rgb565_t)((r * W + x0 + i) * 2654435761u >> 16);
                    fb_text(&b, 10, 15, s, scale, 0xFFFF);
                    for (int r = 0; r < H; r++)
                        if (memcmp(&whole[r * W + x0], &strip[r * sw], (size_t)sw * sizeof strip[0])) {
                            snprintf(at, sizeof at, "U+%04X scale %d, strip %d+%d, row %d", cp, scale, x0, sw, r);
                            TEST_FAIL_MESSAGE(at);
                        }
                }
        }
}

static void test_stock_font_metrics(void)
{
    /* '.' must be much narrower than '0' - proves proportional spacing works */
    TEST_ASSERT_TRUE(fb_stock_w(".", 0, 1, false) < fb_stock_w("0", 0, 1, false) / 2);
    /* advance accumulates with the gap, minus no trailing gap */
    int one = fb_stock_w("0", 4, 1, false), two = fb_stock_w("00", 4, 1, false);
    TEST_ASSERT_EQUAL_INT(one * 2 + 4, two);
    /* unknown characters are skipped, not drawn as garbage */
    TEST_ASSERT_EQUAL_INT(fb_stock_w("0", 0, 1, false), fb_stock_w("0@#$", 0, 1, false));
    /* den halves the size */
    TEST_ASSERT_EQUAL_INT(96, fb_stock_h(1));
    TEST_ASSERT_EQUAL_INT(48, fb_stock_h(2));
}

/* Forum #327: equal-width digits, so the decimal point stays put. */
static void test_stock_tab_digits_equal_width(void)
{
    TEST_ASSERT_TRUE(fb_stock_w("1.111", 6, 1, false) != fb_stock_w("8.888", 6, 1, false));   /* proportional */
    TEST_ASSERT_EQUAL_INT(fb_stock_w("1.111", 6, 1, true), fb_stock_w("8.888", 6, 1, true));
    TEST_ASSERT_EQUAL_INT(fb_stock_w("-1", 6, 1, true), fb_stock_w("-0", 6, 1, true));
    TEST_ASSERT_EQUAL_INT(fb_stock_w(".", 6, 1, true), fb_stock_w(".", 6, 1, false));          /* not the point */
    int tab = fb_stock_w("0", 0, 1, true), widest = 0;
    for (char c = '0'; c <= '9'; c++) {
        char d[2] = { c, 0 };
        int w = fb_stock_w(d, 0, 1, false);
        if (w > widest) widest = w;
        TEST_ASSERT_EQUAL_INT(tab, fb_stock_w(d, 0, 1, true));        /* every digit the same */
    }
    TEST_ASSERT_EQUAL_INT(widest, tab);                                /* the widest one's width */
}

static void test_measure_point_does_not_move(void)
{
    const int right = SCR_W - RAIL_W - 12;               /* screen_measure's right edge */
    int x1 = right - fb_stock_w("1.1111", 6, 1, true) + fb_stock_w("1", 6, 1, true) + 6;
    int x8 = right - fb_stock_w("8.8888", 6, 1, true) + fb_stock_w("8", 6, 1, true) + 6;
    TEST_ASSERT_EQUAL_INT(x8, x1);
    int p1 = right - fb_stock_w("1.1111", 6, 1, false) + fb_stock_w("1", 6, 1, false) + 6;
    int p8 = right - fb_stock_w("8.8888", 6, 1, false) + fb_stock_w("8", 6, 1, false) + 6;
    TEST_ASSERT_TRUE(p1 != p8);                          /* STOCK: it moves, as before */
    const char *r[] = { "1.1111", "8.8888" };
    for (int i = 0; i < 2; i++) {
        screen_measure(&f, &theme_dark, r[i], "V DC", "", false, NULL, 0, "AUTO 5 V", "DCV", true);
        int lit = 0;
        for (int y = BAR_H + 14; y < BAR_H + 14 + fb_stock_h(1); y++)
            for (int x = 0; x < SCR_W - RAIL_W; x++) lit += buf[y * SCR_W + x] == theme_dark.fg;
        TEST_ASSERT_TRUE_MESSAGE(lit > 500, r[i]);
    }
}

static void test_measure_long_reading_fits(void)
{
    const char *r[] = { "-88.888", "-11.111", "-50.000", "overload", "Open" };
    for (int i = 0; i < 5; i++)
        TEST_ASSERT_TRUE_MESSAGE(fb_stock_w(r[i], 6, 1, true) <= SCR_W - RAIL_W - 24, r[i]);
    /* HI-RES's widest, one place more (issue #24): negative in FIXED digits
     * is 3 px over, so its left margin is 9 px, not 12; at least 8 */
    const char *h[] = { "-5.50000", "-55.0000", "-550.000", "-1050.00" };
    for (int i = 0; i < 4; i++)
        TEST_ASSERT_TRUE_MESSAGE(fb_stock_w(h[i], 6, 1, true) <= SCR_W - RAIL_W - 12 - 8, h[i]);
}

static void test_stock_font_paints_within_bounds(void)
{
    fb_clear(&f, 0);
    fb_stock_text(&f, 10, 10, "0.1556", 6, 1, false, 0xFFFF);
    int lit = 0;
    for (int i = 0; i < SCR_W * SCR_H; i++) if (buf[i]) lit++;
    TEST_ASSERT_TRUE_MESSAGE(lit > 500, "stock font painted nothing");
    /* nothing outside the drawn box */
    for (int x = 0; x < 10; x++)
        for (int y = 0; y < SCR_H; y++)
            TEST_ASSERT_EQUAL_HEX16(0, buf[y * SCR_W + x]);
}

/* The big digits as they were drawn from the plain bitmaps, bit by bit: what
 * drawing from the run lengths must match. One glyph, its ink from column
 * x + pad / den. */
static void raw_stock_glyph(fb_t *b, int gi, int x, int pad, int y, int den, rgb565_t c)
{
    const stock_font_t *F = &stock_fonts[0];
    bool o = STOCK_CHARSET[gi] == 'O';               /* wider than its bitmap: the left half, then its mirror */
    for (int col = 0, left = F->met[gi].left; col < (o ? 60 : F->met[gi].width); col++) {
        int sx = left + col;
        if (o && sx > 67 / 2) sx = 67 - sx;
        for (int row = 0; row < F->rows; row++)
            if (stock_font4_bits[gi][sx * F->colbytes + (row >> 3)] & (0x80u >> (row & 7)))
                fb_px(b, x + (pad + col) / den, y + row / den, c);
    }
}

/* Every glyph, whole and half size, FIXED and STOCK widths, drawn whole and
 * in strips at every position (wholly outside, one pixel in, across both
 * edges), and in a band across its middle: the bitmap's pixels, no others. */
static void test_stock_glyphs_match_their_bitmaps(void)
{
    enum { W = 90, H = 110, X = 12, Y = 7 };
    static rgb565_t whole[W * H], strip[W * H];
    static const struct { int w, y0, h; } strips[] = { { W, 0, H }, { 1, 0, H }, { 45, 0, H }, { 45, 40, 20 } };
    for (int gi = 0; gi < STOCK_NGLYPH; gi++)
        for (int mode = 0; mode < 4; mode++) {
            const int den = 1 + (mode & 1);
            const bool tab = mode & 2;
            const char s[2] = { STOCK_CHARSET[gi], 0 };
            const int ink = s[0] == 'O' ? 60 : stock_fonts[0].met[gi].width;
            fb_t w;
            fb_init(&w, whole, W, H);
            fb_clear(&w, 0);
            raw_stock_glyph(&w, gi, X, (fb_stock_w(s, 0, 1, tab) - ink) / 2, Y, den, 0xFFFF);
            for (unsigned k = 0; k < sizeof strips / sizeof strips[0]; k++)
                for (int sw = strips[k].w, y0 = strips[k].y0, x0 = 0; x0 + sw <= W; x0++) {
                    fb_t b;
                    fb_init_band(&b, strip, sw, strips[k].h, x0, y0);
                    fb_clear(&b, 0);
                    fb_stock_text(&b, X, Y, s, 6, den, tab, 0xFFFF);
                    for (int r = 0; r < strips[k].h; r++)
                        if (memcmp(&whole[(y0 + r) * W + x0], &strip[r * sw], (size_t)sw * sizeof strip[0])) {
                            char at[64];
                            snprintf(at, sizeof at, "'%s' 1/%d tab %d, strip %d+%d, row %d", s, den, tab, x0, sw, y0 + r);
                            TEST_FAIL_MESSAGE(at);
                        }
                }
        }
}

/* Drawn in the reading's vertical strips (app_render: as tall as the
 * digits, 100 px wide), the big digits come out exactly as drawn whole:
 * a glyph outside a strip is skipped. */
static void test_stock_font_strips_match_whole(void)
{
    static rgb565_t whole[SCR_W * SCR_H], strip[100 * UI_READ_H];
    for (int den = 1; den <= 2; den++)
        for (int x = -30; x <= 60; x += 45) {
            fb_t w;
            fb_init(&w, whole, SCR_W, SCR_H);
            fb_clear(&w, 0);
            fb_stock_text(&w, x, UI_READ_Y, "-8.O1n", 6, den, true, 0xFFFF);
            for (int x0 = 0; x0 < SCR_W; x0 += 100) {
                int sw = SCR_W - x0 < 100 ? SCR_W - x0 : 100;
                fb_t b;
                fb_init_band(&b, strip, sw, UI_READ_H, x0, UI_READ_Y);
                fb_clear(&b, 0);
                fb_stock_text(&b, x, UI_READ_Y, "-8.O1n", 6, den, true, 0xFFFF);
                for (int r = 0; r < UI_READ_H; r++)
                    TEST_ASSERT_EQUAL_HEX16_ARRAY(&whole[(UI_READ_Y + r) * SCR_W + x0], &strip[r * sw], sw);
            }
        }
}

static void test_themes_are_distinct(void)
{
    TEST_ASSERT_NOT_EQUAL(theme_stock.bg, theme_dark.bg);
    TEST_ASSERT_NOT_EQUAL(theme_dark.bg, theme_amber.bg);
    /* readability: foreground must differ from background in every theme */
    TEST_ASSERT_NOT_EQUAL(theme_stock.fg, theme_stock.bg);
    TEST_ASSERT_NOT_EQUAL(theme_dark.fg, theme_dark.bg);
    TEST_ASSERT_NOT_EQUAL(theme_amber.fg, theme_amber.bg);
}

/* EEVblog #345: the Live view page's Bench theme, in the page's colours
 * (esp32/web/css/app.css body[data-theme=bench]). */
static void test_bench_theme_takes_the_pages_colours(void)
{
    TEST_ASSERT_EQUAL_STRING("bench", theme_bench.name);
    TEST_ASSERT_EQUAL_HEX16(RGB(0x0a, 0x0c, 0x0f), theme_bench.bg);       /* --bg */
    TEST_ASSERT_EQUAL_HEX16(RGB(0xe6, 0xed, 0xf3), theme_bench.fg);       /* --text */
    TEST_ASSERT_EQUAL_HEX16(RGB(0x38, 0xbd, 0xf8), theme_bench.accent);   /* --accent */
    TEST_ASSERT_EQUAL_HEX16(RGB(0x38, 0xbd, 0xf8), theme_bench.trace);
    TEST_ASSERT_EQUAL_HEX16(RGB(0xf5, 0x9e, 0x0b), theme_bench.mean);     /* --mean */
    TEST_ASSERT_EQUAL_HEX16(RGB(0xf8, 0x71, 0x71), theme_bench.warn);     /* --bad */
    TEST_ASSERT_FALSE(theme_bench.title_case);
}

static int count_px(rgb565_t c)
{
    int n = 0;
    for (int i = 0; i < SCR_W * SCR_H; i++) n += buf[i] == c;
    return n;
}

/* The histogram's mean line takes the theme's mean colour, as on the page,
 * so it stands out from bars in the accent's blue; a theme without one
 * keeps the accent. */
static void test_hist_mean_line_in_theme_mean(void)
{
    trace_t t; trace_init(&t);
    for (int i = 0; i < 100; i++) trace_push(&t, (float)(i % 10));
    screen_hist(&f, &theme_bench, &t, "HIST", false, "V", NULL, 0);
    TEST_ASSERT_TRUE(count_px(theme_bench.mean) > 50);
    memset(buf, 0, sizeof buf);
    ui_mini_hist(&f, &theme_bench, &t, 0, 100, 200, 60);
    TEST_ASSERT_EQUAL_INT(60, count_px(theme_bench.mean));
    memset(buf, 0, sizeof buf);
    TEST_ASSERT_EQUAL_HEX16(0, theme_dark.mean);
    ui_mini_hist(&f, &theme_dark, &t, 0, 100, 200, 60);
    TEST_ASSERT_TRUE(count_px(theme_dark.accent) >= 60);
}

/* WCAG contrast ratio x100 between two panel colours (rgb565 widened). */
static double lin(int c, int max)
{
    double v = (double)c / max;
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}
static double lum(rgb565_t c) { return 0.2126 * lin(c >> 11, 31) + 0.7152 * lin((c >> 5) & 63, 63) + 0.0722 * lin(c & 31, 31); }
static int contrast100(rgb565_t a, rgb565_t b)
{
    double la = lum(a), lb = lum(b);
    if (la < lb) { double t = la; la = lb; lb = t; }
    return (int)(100 * (la + 0.05) / (lb + 0.05));
}

/* Studio, the Live view page's light theme (EEVblog #345): dark text on a
 * light page, and every role readable on what it is drawn over. */
static void test_theme_studio_is_light_and_readable(void)
{
    const theme_t *t = &theme_studio;
    TEST_ASSERT_EQUAL_STRING("studio", t->name);
    TEST_ASSERT_TRUE(lum(t->bg) > lum(t->fg));                     /* light */
    TEST_ASSERT_TRUE(contrast100(t->fg, t->bg) >= 700);            /* the reading */
    TEST_ASSERT_TRUE(contrast100(t->chrome_fg, t->bar) >= 700);    /* bar, footer captions */
    TEST_ASSERT_TRUE(contrast100(t->chrome_fg, t->panel) >= 450);  /* softkey values */
    TEST_ASSERT_TRUE(contrast100(t->accent, t->bg) >= 450);        /* units, menu selection */
    TEST_ASSERT_TRUE(contrast100(t->accent, t->panel) >= 300);     /* footer values */
    TEST_ASSERT_TRUE(contrast100(t->label, t->bar) >= 450);        /* softkey labels */
    TEST_ASSERT_TRUE(contrast100(t->dim, t->bg) >= 450);
    TEST_ASSERT_TRUE(contrast100(t->warn, t->bar) >= 300);
    TEST_ASSERT_TRUE(contrast100(t->bg, t->accent) >= 300);        /* mode chip */
    TEST_ASSERT_TRUE(contrast100(t->grid, t->bg) >= 130);          /* graticule visible */
    TEST_ASSERT_FALSE(t->horizon);
}

/* B42: QR codes on the Wi-Fi page, as bitmaps the ESP32 sends. A module is
 * module_px square, black on white, with a 4-module white quiet zone. */
static void test_ui_qr_finder_patterns_dark(void)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    TEST_ASSERT_TRUE(qrcodegen_encodeText("HELLO", tmp, qr, qrcodegen_Ecc_LOW, 1, 10,
                                          qrcodegen_Mask_AUTO, true));
    int n = qrcodegen_getSize(qr), m = 4, x0 = 10, y0 = 20;
    static uint8_t bits[(41 * 41 + 7) / 8];
    memset(bits, 0, sizeof bits);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            if (qrcodegen_getModule(qr, x, y)) bits[(y * n + x) >> 3] |= (uint8_t)(1u << ((y * n + x) & 7));
    fb_clear(&f, RGB(255, 0, 0));
    ui_qr(&f, x0, y0, m, bits, n);
#define AT(mx, my) buf[(y0 + (4 + (my)) * m + m / 2) * SCR_W + x0 + (4 + (mx)) * m + m / 2]
    TEST_ASSERT_EQUAL_HEX16(RGB(255, 255, 255), buf[y0 * SCR_W + x0]);          /* quiet zone */
    TEST_ASSERT_EQUAL_HEX16(RGB(0, 0, 0), AT(3, 3));                             /* finders */
    TEST_ASSERT_EQUAL_HEX16(RGB(0, 0, 0), AT(n - 4, 3));
    TEST_ASSERT_EQUAL_HEX16(RGB(0, 0, 0), AT(3, n - 4));
    TEST_ASSERT_EQUAL_HEX16(RGB(255, 255, 255), AT(1, 1));                       /* finder's white ring */
    TEST_ASSERT_EQUAL_HEX16(RGB(255, 0, 0), buf[(y0 + (n + 8) * m) * SCR_W + x0]);   /* nothing below */
#undef AT
}

/* ---- the themes' highlight ------------------------------------------------- */

static const theme_t *const all_themes[] = {
    &theme_stock, &theme_dark, &theme_amber, &theme_paper,
    &theme_synthwave, &theme_bench, &theme_studio, &theme_phosphor
};

/* The gap between two colours: the sum of the channel differences, on the
 * 8-bit scale. 60 is about the smallest difference a person can see at a
 * glance on the meter's small panel. */
static int colour_gap(rgb565_t a, rgb565_t b)
{
    int ar = ((a >> 11) & 0x1F) * 255 / 31;
    int ag = ((a >> 5) & 0x3F) * 255 / 63;
    int ab = (a & 0x1F) * 255 / 31;
    int br = ((b >> 11) & 0x1F) * 255 / 31;
    int bg = ((b >> 5) & 0x3F) * 255 / 63;
    int bb = (b & 0x1F) * 255 / 31;
    return abs(ar - br) + abs(ag - bg) + abs(ab - bb);
}

/* The current item is drawn in the theme's accent, so the accent has to be
 * a colour of its own: it must not be mistaken for the text around it -
 * the dim text, the soft key labels, the values. */
static void test_every_theme_has_a_highlight_of_its_own(void)
{
    for (unsigned i = 0; i < sizeof all_themes / sizeof all_themes[0]; i++) {
        const theme_t *th = all_themes[i];
        char at[80];
        snprintf(at, sizeof at, "%s: the highlight must not look like the dim text", th->name);
        TEST_ASSERT_TRUE_MESSAGE(colour_gap(th->accent, th->dim) >= 60, at);
        snprintf(at, sizeof at, "%s: the highlight must not look like the soft key labels", th->name);
        TEST_ASSERT_TRUE_MESSAGE(colour_gap(th->accent, th->label) >= 60, at);
        snprintf(at, sizeof at, "%s: the highlight must not look like the values", th->name);
        TEST_ASSERT_TRUE_MESSAGE(colour_gap(th->accent, th->chrome_fg) >= 60, at);
    }
}

/* The main text is the colour of the reading; the highlight must be
 * different from it, so that the current item stands out from the text
 * around it. The stock theme is the one exception, and it is deliberate:
 * its reading is yellow and its highlight is yellow too, as stock looks -
 * the highlight is drawn as a band (a menu row) or as the one key under
 * the cursor (a rail), and both are clear. */
static void test_the_highlight_differs_from_the_main_text(void)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, colour_gap(theme_stock.accent, theme_stock.fg),
                                  "the stock theme's main text is its highlight");
    for (unsigned i = 0; i < sizeof all_themes / sizeof all_themes[0]; i++) {
        const theme_t *th = all_themes[i];
        if (th == &theme_stock) continue;
        char at[80];
        snprintf(at, sizeof at, "%s: the highlight must differ from the main text", th->name);
        TEST_ASSERT_TRUE_MESSAGE(colour_gap(th->accent, th->fg) >= 60, at);
    }
}

/* The current item is drawn in the accent in all three places: the menu's
 * row, the modal's choice and the rail's key under the cursor. */
static void test_the_current_item_is_drawn_in_the_accent(void)
{
    const char *labels[4] = { "A", "B", "C", "D" };
    const char *vals[4] = { "1", "2", "3", "4" };
    const char *items[4] = { "ONE", "TWO", "THREE", "FOUR" };
    static const softkey_t keys[] = {
        { "INPUT", "mA", false, true }, { 0, 0, false, false }, { 0, 0, false, false },
        { 0, 0, false, false }, { "BACK", 0, false, false },
    };
    for (unsigned i = 0; i < sizeof all_themes / sizeof all_themes[0]; i++) {
        const theme_t *th = all_themes[i];
        screen_menu(&f, th, "MENU", labels, vals, 4, 1, NULL, 0);
        TEST_ASSERT_TRUE_MESSAGE(rows_with(th->accent, 10) > 0, "the menu's row");
        fb_clear(&f, th->bg);
        screen_modal_pick(&f, th, "PICK", items, 4, 1);
        TEST_ASSERT_TRUE_MESSAGE(rows_with(th->accent, 40) > 0, "the modal's choice");
        fb_clear(&f, th->bg);
        screen_measure(&f, th, "1.000", "V", "", false, keys, UI_NKEYS, "AUTO", "DCV", true);
        int n = 0;                                  /* the rail's key under the cursor */
        for (int y = 0; y < SCR_H / UI_NKEYS; y++)
            for (int x = SCR_W - RAIL_W; x < SCR_W; x++)
                if (buf[y * SCR_W + x] == th->accent) n++;
        TEST_ASSERT_TRUE_MESSAGE(n > 0, "the rail's key");
    }
}

/* The top bar's alarm marker: a green A just left of the battery gauge, or
 * at the right edge when the gauge is off; nothing outside the bar moves. */
static void test_the_top_bar_shows_the_alarm_marker(void)
{
    static rgb565_t off[SCR_W * SCR_H];
    const int ar = SCR_W - RAIL_W - 10;                   /* gauge off: right edge */
    const int aw = fb_text_w("A", 2);
    int n = 0, minx = SCR_W, maxx = -1, ok = 0;

    ui_set_alarm(false);
    ui_set_battery(-1);
    fb_init(&f, buf, SCR_W, SCR_H);
    screen_measure(&f, &theme_dark, "1.0000", "V DC", "", false, NULL, 0, "AUTO 5 V", "DCV", true);
    memcpy(off, buf, sizeof off);

    ui_set_alarm(true);
    screen_measure(&f, &theme_dark, "1.0000", "V DC", "", false, NULL, 0, "AUTO 5 V", "DCV", true);
    for (int y = 0; y < BAR_H; y++)
        for (int x = 0; x < SCR_W; x++) {
            rgb565_t p = buf[y * SCR_W + x];
            if (p == off[y * SCR_W + x]) continue;
            n++;
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
            if (p == theme_dark.ok) ok++;
        }
    TEST_ASSERT_TRUE_MESSAGE(n > 0, "the A was not drawn");
    TEST_ASSERT_TRUE_MESSAGE(ok > 0, "the A is not in the status green");
    TEST_ASSERT_TRUE(minx >= ar - aw - 2);
    TEST_ASSERT_TRUE(maxx <= ar + 1);
    for (int y = BAR_H; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            TEST_ASSERT_EQUAL_HEX16(off[y * SCR_W + x], buf[y * SCR_W + x]);

    /* With the battery gauge on, the A moves left of it with a gap. */
    const int bx = SCR_W - RAIL_W - 10 - 3 - 28;          /* battery body's left */
    ui_set_battery(50);
    ui_set_alarm(false);
    screen_measure(&f, &theme_dark, "1.0000", "V DC", "", false, NULL, 0, "AUTO 5 V", "DCV", true);
    memcpy(off, buf, sizeof off);
    ui_set_alarm(true);
    screen_measure(&f, &theme_dark, "1.0000", "V DC", "", false, NULL, 0, "AUTO 5 V", "DCV", true);
    n = 0; minx = SCR_W; maxx = -1;
    for (int y = 0; y < BAR_H; y++)
        for (int x = 0; x < SCR_W; x++) {
            if (buf[y * SCR_W + x] == off[y * SCR_W + x]) continue;
            n++;
            if (x < minx) minx = x;
            if (x > maxx) maxx = x;
        }
    TEST_ASSERT_TRUE(n > 0);
    TEST_ASSERT_TRUE(maxx <= bx - 8);
    TEST_ASSERT_TRUE(minx >= bx - 8 - aw - 2);

    ui_set_alarm(false);
    ui_set_battery(-1);
}

static void test_boot_logo_draws_whole_and_bands(void)
{
    static rgb565_t whole[SCR_W * SCR_H], strip[SCR_W * 32];
    fb_t w; fb_init(&w, whole, SCR_W, SCR_H);
    ui_boot_logo(&w);
    int orange = 0, white = 0, bg = 0, other = 0;
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        if (whole[i] == BOOT_LOGO_ORANGE) orange++;
        else if (whole[i] == BOOT_LOGO_WHITE) white++;
        else if (whole[i] == BOOT_LOGO_BG) bg++;
        else other++;
    }
    TEST_ASSERT_EQUAL_INT(BOOT_LOGO_ORANGE_PX, orange);
    TEST_ASSERT_EQUAL_INT(BOOT_LOGO_WHITE_PX, white);
    TEST_ASSERT_EQUAL_INT(BOOT_LOGO_BG_PX + SCR_W * SCR_H - BOOT_LOGO_W * BOOT_LOGO_H, bg);
#if BOOT_LOGO_BPP == 2
    TEST_ASSERT_EQUAL_INT(0, other);              /* flat brand colours only */
#else
    TEST_ASSERT_TRUE(other > 0);                  /* the blend palette */
#endif
    TEST_ASSERT_EQUAL_HEX16(BOOT_LOGO_BG, whole[0]);
    /* A band is exactly the rows of the whole frame it covers, in and out
     * of the logo. */
    fb_t b; fb_init_band(&b, strip, SCR_W, 32, 0, 48);
    ui_boot_logo(&b);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(&whole[48 * SCR_W], strip, SCR_W * 32);
    fb_init_band(&b, strip, SCR_W, 32, 0, 0);
    ui_boot_logo(&b);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(&whole[0], strip, SCR_W * 32);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_trace_is_fifo);
    RUN_TEST(test_trace_wraps_and_keeps_newest);
    RUN_TEST(test_trace_range_pads_and_handles_flat);
    RUN_TEST(test_text_widths_add_up_and_grow_with_scale);
    RUN_TEST(test_unit_symbols_on_screen);
    RUN_TEST(test_title_case_labels);
    RUN_TEST(test_label_text_is_bounded_and_antialiased);
    RUN_TEST(test_bar_graph_draws_to_scale);
    RUN_TEST(test_bar_centre_draws_as_before);
    RUN_TEST(test_bar_on_full_width_either_sign);
    RUN_TEST(test_clipping_does_not_corrupt_memory);
    RUN_TEST(test_screens_actually_paint);
    RUN_TEST(test_plot_fixed_scale_clips_to_the_box);
    RUN_TEST(test_menu_keeps_selection_visible);
    RUN_TEST(test_the_modal_picker_scrolls_a_long_list);
    RUN_TEST(test_label_strips_match_whole);
    RUN_TEST(test_stock_font_metrics);
    RUN_TEST(test_stock_font_paints_within_bounds);
    RUN_TEST(test_stock_tab_digits_equal_width);
    RUN_TEST(test_measure_point_does_not_move);
    RUN_TEST(test_measure_long_reading_fits);
    RUN_TEST(test_stock_glyphs_match_their_bitmaps);
    RUN_TEST(test_stock_font_strips_match_whole);
    RUN_TEST(test_themes_are_distinct);
    RUN_TEST(test_bench_theme_takes_the_pages_colours);
    RUN_TEST(test_hist_mean_line_in_theme_mean);
    RUN_TEST(test_theme_studio_is_light_and_readable);
    RUN_TEST(test_ui_qr_finder_patterns_dark);
    RUN_TEST(test_every_theme_has_a_highlight_of_its_own);
    RUN_TEST(test_the_highlight_differs_from_the_main_text);
    RUN_TEST(test_the_current_item_is_drawn_in_the_accent);
    RUN_TEST(test_the_top_bar_shows_the_alarm_marker);
    RUN_TEST(test_boot_logo_draws_whole_and_bands);
    return UNITY_END();
}
