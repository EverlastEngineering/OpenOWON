/* esp32/lib/health: what went wrong, kept across a restart, and when a
 * Link that stopped serving restarts itself (issue #55). On rc7 a page
 * reloading during an HTTPS check hung the Link until a power cycle. */
#include <unity.h>
#include <stdio.h>
#include <string.h>

#include "health.h"

void setUp(void) {}
void tearDown(void) {}

/* The record lives in RTC memory that a restart keeps and a power-on
 * fills with noise: noise or a power-on starts it afresh, a restart keeps
 * it, and each start is counted. */
static void test_the_record_survives_a_restart_not_a_power_on(void)
{
    hl_rec_t r;
    memset(&r, 0xA7, sizeof r);                 /* power-on noise */
    hl_boot(&r, false);
    TEST_ASSERT_TRUE(hl_valid(&r));
    TEST_ASSERT_EQUAL_UINT32(1, r.starts);
    TEST_ASSERT_EQUAL_UINT32(0, r.af_n);
    hl_alloc_failed(&r, 4096, 0x1800, "heap_caps_malloc", "httpd", 42);
    hl_boot(&r, false);                         /* a restart: kept */
    TEST_ASSERT_EQUAL_UINT32(2, r.starts);
    TEST_ASSERT_EQUAL_UINT32(1, r.af_n);
    hl_boot(&r, true);                          /* a power-on: cleared */
    TEST_ASSERT_EQUAL_UINT32(1, r.starts);
    TEST_ASSERT_EQUAL_UINT32(0, r.af_n);
    r.af_n = 7;                                 /* a stray write: the sum no longer matches */
    TEST_ASSERT_FALSE(hl_valid(&r));
    hl_boot(&r, false);
    TEST_ASSERT_EQUAL_UINT32(0, r.af_n);
}

/* A failed allocation: counted, the last one's size, caps, the heap
 * function and the task that asked; names cut to fit and kept to what
 * JSON can carry as is. */
static void test_alloc_failures_are_kept(void)
{
    hl_rec_t r;
    hl_boot(&r, true);
    hl_alloc_failed(&r, 100, 0x800, "heap_caps_malloc", "tiT", 5);
    hl_alloc_failed(&r, 16404, 0x1800, "heap_caps_calloc_and_then_some_more", "ht\"tpd", 61);
    TEST_ASSERT_TRUE(hl_valid(&r));
    TEST_ASSERT_EQUAL_UINT32(2, r.af_n);
    TEST_ASSERT_EQUAL_UINT32(16404, r.af_size);
    TEST_ASSERT_EQUAL_UINT32(0x1800, r.af_caps);
    TEST_ASSERT_EQUAL_UINT32(61, r.af_up_s);
    TEST_ASSERT_EQUAL_UINT32(1, r.af_start);
    TEST_ASSERT_EQUAL_STRING("heap_caps_calloc_and_then_s", r.af_fn);
    TEST_ASSERT_EQUAL_STRING("ht_tpd", r.af_task);
    hl_alloc_failed(&r, 8, 0, NULL, NULL, 70);
    TEST_ASSERT_EQUAL_STRING("", r.af_fn);

    char j[300];
    hl_boot(&r, false);                         /* seen from the next start */
    hl_json_alloc(&r, j, sizeof j);
    TEST_ASSERT_EQUAL_STRING("{\"n\":3,\"size\":8,\"caps\":0,\"fn\":\"\",\"task\":\"\",\"starts_ago\":1,\"up_s\":70}", j);
    hl_boot(&r, true);
    hl_json_alloc(&r, j, sizeof j);
    TEST_ASSERT_EQUAL_STRING("{\"n\":0}", j);
}

static hl_live_t l;
static hl_rec_t rec;

static hl_why_t step(uint32_t now, bool web, bool net, bool busy)
{
    hl_in_t in = { .now = now, .web = web, .net = net, .busy = busy };
    return hl_live_step(&l, &rec, &in);
}

/* The web server answers its probe every few seconds: nothing happens.
 * Silent for over HL_WEB_MS: restart (rc7: no HTTP answer, ever). */
static void test_a_silent_web_server_restarts_the_link(void)
{
    hl_boot(&rec, true);
    hl_live_init(&l, 1000);
    uint32_t t = 1000;
    for (; t < 1000 + 10 * 60000; t += 1000) TEST_ASSERT_EQUAL_INT(HL_OK, step(t, t % 5000 == 0, true, false));
    uint32_t last = t - 1000;
    for (; t - last <= HL_WEB_MS; t += 1000) TEST_ASSERT_EQUAL_INT(HL_OK, step(t, false, true, false));
    TEST_ASSERT_EQUAL_INT(HL_WEB, step(t, false, true, false));
}

/* No network at all (not joined, no setup network) for longer than the
 * fallback machine ever takes to bring the setup network up (a drop gets
 * 120 s): Wi-Fi is stuck. A network that's up, or the radio switched off
 * by the meter's setting (the glue says net), never is. */
static void test_no_network_for_too_long_restarts(void)
{
    TEST_ASSERT_TRUE(HL_NET_MS > 120000u + 30000u);
    hl_boot(&rec, true);
    hl_live_init(&l, 0);
    uint32_t t = 0;
    for (; t <= HL_NET_MS; t += 1000) TEST_ASSERT_EQUAL_INT(HL_OK, step(t, true, false, false));
    TEST_ASSERT_EQUAL_INT(HL_NET, step(t, true, false, false));
}

/* Never during a Link or meter install, a download or an upload: and the
 * clocks start again after it, so a long install isn't counted against
 * the server. */
static void test_never_during_an_install(void)
{
    hl_boot(&rec, true);
    hl_live_init(&l, 0);
    uint32_t t = 0;
    for (; t < 15 * 60000; t += 1000) TEST_ASSERT_EQUAL_INT(HL_OK, step(t, false, false, true));
    uint32_t end = t - 1000;                    /* the last busy step */
    for (; t - end <= HL_WEB_MS; t += 1000) TEST_ASSERT_EQUAL_INT(HL_OK, step(t, false, true, false));
    TEST_ASSERT_EQUAL_INT(HL_WEB, step(t, false, true, false));
}

/* No loop: after HL_ROW_MAX restarts in a row it holds (stays up, and
 * says why in /api/status) until it has been well for HL_GOOD_MS, or a
 * power cycle. A restart is recorded with why and the heap then. */
static void test_restarts_do_not_loop(void)
{
    hl_boot(&rec, true);
    for (unsigned i = 0; i < HL_ROW_MAX; i++) {
        hl_live_init(&l, 0);
        TEST_ASSERT_EQUAL_INT(HL_WEB, step(HL_WEB_MS + 1, false, true, false));
        hl_restarting(&rec, HL_WEB, 61, 30284, 1200, 16384);
        hl_boot(&rec, false);
        TEST_ASSERT_EQUAL_INT(HL_WEB, hl_last_restart(&rec));
    }
    TEST_ASSERT_EQUAL_UINT32(HL_ROW_MAX, rec.rs_row);
    hl_live_init(&l, 0);
    TEST_ASSERT_EQUAL_INT(HL_OK, step(HL_WEB_MS + 1, false, true, false));   /* held */
    TEST_ASSERT_EQUAL_INT(HL_WEB, l.held);

    char j[300];
    hl_json_restart(&rec, l.held, j, sizeof j);
    TEST_ASSERT_EQUAL_STRING("{\"n\":2,\"row\":2,\"why\":\"web\",\"starts_ago\":1,\"up_s\":61,"
                             "\"heap_free\":30284,\"heap_min\":1200,\"heap_largest\":16384,\"held\":\"web\"}", j);

    /* well again for HL_GOOD_MS: the row starts again, so a later hang restarts */
    hl_boot(&rec, false);
    hl_live_init(&l, 0);
    TEST_ASSERT_EQUAL_INT(HL_OK, hl_last_restart(&rec));        /* the held start ended some other way */
    uint32_t t = 0;
    for (; t <= HL_GOOD_MS; t += 1000) step(t, true, true, false);
    TEST_ASSERT_EQUAL_UINT32(0, rec.rs_row);
    TEST_ASSERT_TRUE(hl_valid(&rec));
    TEST_ASSERT_EQUAL_INT(HL_OK, l.held);
    uint32_t last = t - 1000;
    for (; t - last <= HL_WEB_MS; t += 1000) step(t, false, true, false);
    TEST_ASSERT_EQUAL_INT(HL_WEB, step(t, false, true, false));
}

/* Nothing recorded: an empty restart record says so. */
static void test_no_restart_json(void)
{
    hl_boot(&rec, true);
    char j[300];
    hl_json_restart(&rec, HL_OK, j, sizeof j);
    TEST_ASSERT_EQUAL_STRING("{\"n\":0,\"row\":0,\"held\":\"\"}", j);
    TEST_ASSERT_EQUAL_INT(HL_OK, hl_last_restart(&rec));
    TEST_ASSERT_EQUAL_STRING("net", hl_why_name(HL_NET));
}

static int file_has(const char *path, const char *s)
{
    FILE *f = fopen(path, "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, "run from the repository root");
    char line[512];
    int n = 0;
    while (fgets(line, sizeof line, f)) if (strstr(line, s)) n++;
    fclose(f);
    return n;
}

/* The glue: the record in RTC memory, the hook registered first thing,
 * the check once everything is up; the probe never sent during an
 * install, and busy covers both installs, a download and an upload. */
static void test_the_glue(void)
{
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/health.c", "static RTC_NOINIT_ATTR hl_rec_t rec;"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/health.c", "heap_caps_register_failed_alloc_callback(on_alloc_failed)"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/health.c", ".busy = link_busy() || release_busy() || web_busy()"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/main.c", "    health_start();"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/main.c", "    health_run();"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/link.c", "if (!updating && !mux_raw(&mux)) web_probe(t);"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/wifi.c", "wlog_add('W', "));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/web.c", "\\\"alloc_fail\\\":%s,\\\"stuck\\\":%s"));
    /* a page's hello takes no heap for the settings list */
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/web.c", "link_settings_dup"));
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/link.c", "malloc(sizeof settings_raw"));
}

/* The heap's headroom (issue #55): Wi-Fi's IRAM speed-ups off (19,968 B
 * back to the heap, measured with riscv32-esp-elf-size), four static RX
 * buffers fewer, no fewer than the AMPDU RX window. */
static void test_the_headroom_options(void)
{
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/sdkconfig.defaults", "# CONFIG_ESP_WIFI_IRAM_OPT is not set"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/sdkconfig.defaults", "# CONFIG_ESP_WIFI_RX_IRAM_OPT is not set"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/sdkconfig.defaults", "CONFIG_ESP_WIFI_STATIC_RX_BUFFER_NUM=6"));
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/sdkconfig.defaults", "CONFIG_ESP_WIFI_RX_BA_WIN"));   /* ESP-IDF's 6 */
    /* the release script also checks the "is not set" lines against a stale sdkconfig.c3 */
    TEST_ASSERT_EQUAL_INT(1, file_has("scripts/link-release.sh", "is not set$' \"$HERE/esp32/sdkconfig.defaults\""));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_record_survives_a_restart_not_a_power_on);
    RUN_TEST(test_alloc_failures_are_kept);
    RUN_TEST(test_a_silent_web_server_restarts_the_link);
    RUN_TEST(test_no_network_for_too_long_restarts);
    RUN_TEST(test_never_during_an_install);
    RUN_TEST(test_restarts_do_not_loop);
    RUN_TEST(test_no_restart_json);
    RUN_TEST(test_the_glue);
    RUN_TEST(test_the_headroom_options);
    return UNITY_END();
}
