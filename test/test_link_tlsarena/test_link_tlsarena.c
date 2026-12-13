/* esp32/lib/tlsarena: TLS's own memory (issue #53). On the Link the arena
 * is ESP-IDF's multi_heap over a static block; here a bump allocator over
 * a byte array stands in, and the heap is malloc. */
#include <unity.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tlsarena.h"
#include "../../esp32/src/board.h"
#include "relcheck.h"

static uint8_t arena[256];
static size_t used;
static int arena_frees, heap_frees;

static void *a_alloc(void *ctx, size_t n)
{
    (void)ctx;
    n = (n + 7) & ~(size_t)7;
    if (used + n > sizeof arena) return NULL;
    void *p = arena + used;
    memset(p, 0xA5, n);                         /* dirty: ta_calloc must zero it */
    used += n;
    return p;
}
static void a_free(void *ctx, void *p) { (void)ctx; (void)p; arena_frees++; }
static size_t a_free_size(void *ctx) { (void)ctx; return sizeof arena - used; }
static void *h_alloc(size_t n) { void *p = malloc(n); if (p) memset(p, 0x5A, n); return p; }
static void h_free(void *p) { heap_frees++; free(p); }

static ta_t t;

void setUp(void)
{
    used = 0;
    arena_frees = heap_frees = 0;
    t = (ta_t){ .a_alloc = a_alloc, .a_free = a_free, .lo = arena, .hi = arena + sizeof arena,
                .h_alloc = h_alloc, .h_free = h_free };
}
void tearDown(void) {}

static int all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) if (p[i]) return 0;
    return 1;
}

/* mbedTLS's calloc: from the arena while it has room, zeroed; freed back
 * to it by address. */
static void test_calloc_takes_the_arena_first(void)
{
    uint8_t *p = ta_calloc(&t, 4, 10);
    TEST_ASSERT_NOT_NULL(p);
    TEST_ASSERT_TRUE(p >= arena && p < arena + sizeof arena);
    TEST_ASSERT_TRUE(all_zero(p, 40));
    TEST_ASSERT_EQUAL_UINT32(0, t.spills);
    ta_free(&t, p);
    TEST_ASSERT_EQUAL_INT(1, arena_frees);
    TEST_ASSERT_EQUAL_INT(0, heap_frees);
}

/* Full arena: the heap takes it (a check still works, as before the
 * arena), counted so the bench can size the arena; freed to the heap. */
static void test_full_arena_spills_to_the_heap(void)
{
    TEST_ASSERT_NOT_NULL(ta_calloc(&t, 1, 200));
    uint8_t *p = ta_calloc(&t, 1, 100);
    TEST_ASSERT_NOT_NULL(p);
    TEST_ASSERT_FALSE(p >= arena && p < arena + sizeof arena);
    TEST_ASSERT_TRUE(all_zero(p, 100));
    TEST_ASSERT_EQUAL_UINT32(1, t.spills);
    TEST_ASSERT_EQUAL_UINT32(100, t.spill_max);
    ta_free(&t, p);
    TEST_ASSERT_EQUAL_INT(1, heap_frees);
    TEST_ASSERT_EQUAL_INT(0, arena_frees);
}

/* Blocks mbedTLS got before the hooks were set (PSA's start-up) came from
 * the heap and go back there; NULL is a no-op. */
static void test_free_routes_by_address(void)
{
    void *early = malloc(16);
    ta_free(&t, early);
    TEST_ASSERT_EQUAL_INT(1, heap_frees);
    ta_free(&t, NULL);
    TEST_ASSERT_EQUAL_INT(1, heap_frees);
    TEST_ASSERT_EQUAL_INT(0, arena_frees);
}

/* n * size overflowing is refused, not wrapped; zero bytes still give a
 * pointer that can be freed. */
static void test_calloc_edges(void)
{
    TEST_ASSERT_NULL(ta_calloc(&t, SIZE_MAX / 2, 4));
    void *z = ta_calloc(&t, 0, 8);
    TEST_ASSERT_NOT_NULL(z);
    ta_free(&t, z);
    TEST_ASSERT_EQUAL_INT(1, arena_frees);
}

/* No arena registered (lo == hi == NULL): everything is the heap's. */
static void test_no_arena_is_the_heap(void)
{
    ta_t h = { .h_alloc = h_alloc, .h_free = h_free };
    void *p = ta_calloc(&h, 2, 8);
    TEST_ASSERT_NOT_NULL(p);
    TEST_ASSERT_TRUE(all_zero(p, 16));
    ta_free(&h, p);
    TEST_ASSERT_EQUAL_INT(1, heap_frees);
}

/* The least free during a check (issue #55): the arena's own minimum
 * counts since start, Wi-Fi's supplicant included, and the bench read it
 * only at idle. ta_watch starts a check's figure at what is free then;
 * each allocation from the arena lowers it, a spill doesn't. */
static void test_watch_keeps_the_least_free_during_a_check(void)
{
    t.a_free_size = a_free_size;
    TEST_ASSERT_NOT_NULL(ta_calloc(&t, 1, 40));         /* before the check: not its */
    ta_watch(&t);
    TEST_ASSERT_EQUAL_size_t(256 - 40, t.low);
    void *p = ta_calloc(&t, 1, 100);                    /* rounded to 104 */
    TEST_ASSERT_EQUAL_size_t(256 - 144, t.low);
    ta_free(&t, p);
    TEST_ASSERT_EQUAL_size_t(256 - 144, t.low);         /* the least, not the latest */
    TEST_ASSERT_NOT_NULL(ta_calloc(&t, 1, 200));        /* spilled to the heap */
    TEST_ASSERT_EQUAL_size_t(256 - 144, t.low);
    used = 0;
    ta_watch(&t);                                       /* the next check */
    TEST_ASSERT_EQUAL_size_t(256, t.low);
}

/* The gate before a check or a download (bench, rc6): plain http:// needs
 * only its buffer, anywhere, never TLS's block. With 27,648 B the largest
 * block left, an http:// developer manifest was refused "not enough free
 * memory for HTTPS". */
static void test_http_needs_only_its_buffer(void)
{
    TEST_ASSERT_TRUE(ta_room(false, 27648, 0, 4096, 32768));
    TEST_ASSERT_TRUE(ta_room(false, 1024, 40000, 4096, 32768));   /* the arena holds it */
    TEST_ASSERT_TRUE(ta_room(false, 2048, 0, 2048, 32768));       /* a download chunk */
    TEST_ASSERT_FALSE(ta_room(false, 4095, 4095, 4096, 32768));
}

/* https:// needs TLS's block in the arena or the heap, and the buffer
 * beside it (in the same pool if it holds both). */
static void test_https_needs_the_tls_block(void)
{
    const size_t need = 32768, buf = 4096;
    TEST_ASSERT_TRUE(ta_room(true, 1024, 39000, buf, need));       /* a fresh arena */
    TEST_ASSERT_TRUE(ta_room(true, 4096, 33000, buf, need));       /* TLS in the arena, buffer in the heap */
    TEST_ASSERT_TRUE(ta_room(true, 37000, 0, buf, need));          /* no arena: the old rule */
    TEST_ASSERT_TRUE(ta_room(true, 33000, 4096, buf, need));       /* TLS in the heap, buffer in the arena */
    TEST_ASSERT_FALSE(ta_room(true, 27648, 20000, buf, need));     /* rc6, fragmented, no arena to speak of */
    TEST_ASSERT_FALSE(ta_room(true, 2048, 33000, buf, need));      /* TLS fits, the buffer nowhere */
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

/* The glue: mbedTLS is handed the arena, which ESP-IDF allows only in its
 * custom mode; the worker's stack is static; nothing in release.c takes a
 * TLS-sized block from the heap or sizes by the old TLS share; every gate
 * goes through ta_room. */
static void test_the_glue_uses_the_arena(void)
{
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/sdkconfig.defaults", "CONFIG_MBEDTLS_CUSTOM_MEM_ALLOC=y"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/release.c", "mbedtls_platform_set_calloc_free(tls_calloc, tls_free)"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/release.c", "xTaskCreateStatic("));
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/release.c", "xTaskCreate("));
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/release.c", " malloc("));     /* buffers: tls_calloc */
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/release.c", "LINK_TLS_HEAP"));
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/release.c", "ta_room("));
    TEST_ASSERT_EQUAL_INT(0, file_has("esp32/src/board.h", "LINK_TLS_HEAP"));
}

/* The backlog keeps rc6's size (~650 readings): the check's memory, now
 * static (arena and stack), plus the heap reserve is no more than #49's
 * 72 KB reserve, which held them both, and the 24 KB that issue #55 took
 * out of IRAM and Wi-Fi's static RX buffers (19,968 B measured, and four
 * buffers of ~1.6 KB) to raise the floor. */
static void test_the_backlog_keeps_its_size(void)
{
    TEST_ASSERT_LESS_OR_EQUAL_INT(72 * 1024 + 19968 + 4 * 1600,
                                  BACKLOG_RESERVE + LINK_TLS_ARENA + LINK_RELEASE_STACK);
    TEST_ASSERT_EQUAL_INT(LINK_HEAP_FLOOR, BACKLOG_RESERVE);
    /* issue #55's target: 32 KB free at the least through checks with
     * page reloads, above the floor's transients (board.h: ~6 + 4 + 10 KB) */
    TEST_ASSERT_GREATER_OR_EQUAL_INT(32 * 1024 + 20 * 1024, LINK_HEAP_FLOOR + 8 * 1024);   /* + main's stack, back after start */
    /* a fresh arena passes the HTTPS gate on its own, its TLSF control
     * (~1.5 KB) and the fetched manifest taken */
    TEST_ASSERT_TRUE(ta_room(true, 0, LINK_TLS_ARENA - 2048 - 512, RC_BODY_MAX, LINK_TLS_NEED));
}

/* The arena sized to the peak (issue #59). Measured, link-0.2.2-rc8: a
 * check (github.com, 404) left 20,300 B of 40,156 free, so it used 19,856
 * B, its 4 KB body and the manifest included; TLSF's control took 804 B of
 * the 40 KB. A download is one TLS session at a time: on a redirect to
 * another host esp_http_client_set_url closes the first connection
 * (esp_tls_conn_destroy) before the second opens. Its peak: a full 16 KB
 * record in the dynamic RX buffer (esp_mbedtls_add_rx_buffer: the record,
 * 13 header, 16 IV, 48 MAC, 256 padding, 8 for its own header), the
 * session's keys (~2 KB; the peer's certificates are freed after the
 * handshake, CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE off), and the 2 KB
 * chunk (release.c DL_CHUNK). Both with 4 KB to spare; what is saved goes
 * to the heap, not the backlog (the floor rises by as much). */
static void test_the_arena_fits_the_peak(void)
{
    const int control = 804, margin = 4096;
    const int check = 40156 - 20300;
    const int record = 16384 + 24 + 13 + 16 + 48 + 256 + 8;
    const int download = record + 2048 + 2048;
    TEST_ASSERT_EQUAL_INT(1, file_has("esp32/src/release.c", "#define DL_CHUNK 2048"));
    TEST_ASSERT_GREATER_OR_EQUAL_INT(control + check + margin, LINK_TLS_ARENA);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(control + download + margin, LINK_TLS_ARENA);
    TEST_ASSERT_LESS_OR_EQUAL_INT(28 * 1024, LINK_TLS_ARENA);
    /* the gate: a download's TLS in one place, and a fresh arena passes it
     * for a download as for a check (above) */
    TEST_ASSERT_GREATER_OR_EQUAL_INT(download - 2048, LINK_TLS_NEED);
    TEST_ASSERT_TRUE(ta_room(true, 0, LINK_TLS_ARENA - control, 2048, LINK_TLS_NEED));
    /* the floor takes what the arena gave back: rc8's 48 KB + 40 KB */
    TEST_ASSERT_GREATER_OR_EQUAL_INT(48 * 1024, LINK_HEAP_FLOOR);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(48 * 1024 + 40 * 1024, LINK_HEAP_FLOOR + LINK_TLS_ARENA);
    /* rc8's heap_min, 21,600 B with the 48 KB floor, then reaches the
     * 32 KB target */
    TEST_ASSERT_GREATER_OR_EQUAL_INT(32 * 1024, 21600 + LINK_HEAP_FLOOR - 48 * 1024);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_calloc_takes_the_arena_first);
    RUN_TEST(test_full_arena_spills_to_the_heap);
    RUN_TEST(test_free_routes_by_address);
    RUN_TEST(test_calloc_edges);
    RUN_TEST(test_no_arena_is_the_heap);
    RUN_TEST(test_watch_keeps_the_least_free_during_a_check);
    RUN_TEST(test_http_needs_only_its_buffer);
    RUN_TEST(test_https_needs_the_tls_block);
    RUN_TEST(test_the_glue_uses_the_arena);
    RUN_TEST(test_the_backlog_keeps_its_size);
    RUN_TEST(test_the_arena_fits_the_peak);
    return UNITY_END();
}
