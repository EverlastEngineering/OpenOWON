/* esp32/lib/ring: the readings backlog and the WebSocket frame that carries
 * readings to the page. The frame vector here is repeated in the page's
 * tests (esp32/web/test), so both ends agree byte for byte. */
#include <unity.h>
#include <string.h>

#include "ring.h"

void setUp(void) {}
void tearDown(void) {}

static void test_ring_overwrites_oldest(void)
{
    rg_item_t mem[4];
    rg_t r;
    rg_init(&r, mem, 4);
    for (uint32_t i = 0; i < 6; i++) { rg_item_t it = { i, (float)i, 0, 0 }; rg_push(&r, &it); }
    TEST_ASSERT_EQUAL_UINT32(4, rg_count(&r));
    rg_item_t o;
    TEST_ASSERT_TRUE(rg_at(&r, 0, &o));
    TEST_ASSERT_EQUAL_UINT32(2, o.seq);
    TEST_ASSERT_TRUE(rg_at(&r, 3, &o));
    TEST_ASSERT_EQUAL_UINT32(5, o.seq);
    TEST_ASSERT_FALSE(rg_at(&r, 4, &o));
}

/* Issue #49: with too little heap at start the backlog got no memory,
 * rg_init(&r, NULL, 0), and the meter's first reading crashed the Link
 * (rg_push wrote through NULL, then % 0). An empty ring takes readings and
 * drops them, reads nothing, and frames from it are still valid. */
static void test_zero_capacity_ring_is_safe(void)
{
    rg_t r;
    rg_init(&r, NULL, 0);
    for (uint32_t i = 0; i < 3; i++) { rg_item_t it = { i, 1.0f, 0, 0 }; rg_push(&r, &it); }
    TEST_ASSERT_EQUAL_UINT32(0, rg_count(&r));
    rg_item_t o;
    TEST_ASSERT_FALSE(rg_at(&r, 0, &o));
    uint8_t out[16];
    TEST_ASSERT_EQUAL_size_t(RG_FRAME_HDR, rg_frame_from(&r, 0, 256, out, sizeof out));
    TEST_ASSERT_EQUAL_HEX8(1, out[0]);
    TEST_ASSERT_EQUAL_HEX8(0, out[5]);                 /* n = 0 */
    TEST_ASSERT_EQUAL_HEX8(0, out[6]);
}

/* The page's backlog frames come straight from the ring (no copy of 256
 * readings on the side): the same bytes as rg_frame of the same readings. */
static void test_frame_from_ring_matches_frame(void)
{
    rg_item_t mem[5];
    rg_t r;
    rg_init(&r, mem, 5);
    for (uint32_t i = 0; i < 8; i++) {
        rg_item_t it = { 100 + i + (i == 7 ? 300 : 0), (float)i, 0.5f, (uint8_t)i };   /* a gap before the last */
        rg_push(&r, &it);
    }
    rg_item_t want[5];
    for (uint32_t i = 0; i < 5; i++) TEST_ASSERT_TRUE(rg_at(&r, i, &want[i]));
    uint8_t a[64], b[64];
    size_t na = rg_frame(want + 1, 3, a, sizeof a);
    TEST_ASSERT_EQUAL_size_t(RG_FRAME_HDR + 3 * RG_FRAME_ITEM, na);
    TEST_ASSERT_EQUAL_size_t(na, rg_frame_from(&r, 1, 3, b, sizeof b));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(a, b, na);
    na = rg_frame(want + 3, 2, a, sizeof a);           /* asked past the end: what's there */
    TEST_ASSERT_EQUAL_size_t(na, rg_frame_from(&r, 3, 10, b, sizeof b));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(a, b, na);
    TEST_ASSERT_EQUAL_size_t(0, rg_frame_from(&r, 0, 5, b, 20));     /* too small: nothing */
}

/* How many readings the backlog gets from the heap left at start: what is
 * above the reserve (in one block), at most max. Fewer than min: min
 * anyway if the floor stays free (the release check then waits for
 * memory, the page still gets history); 0 only if even that can't be. */
static void test_backlog_size_from_heap(void)
{
    const size_t K = 1024, it = sizeof(rg_item_t);
    TEST_ASSERT_EQUAL_UINT32(16 * K / it, rg_items_for(88 * K, 60 * K, 72 * K, 24 * K, 256, 6000));
    TEST_ASSERT_EQUAL_UINT32(8 * K / it, rg_items_for(88 * K, 8 * K, 72 * K, 24 * K, 256, 6000));   /* one block */
    TEST_ASSERT_EQUAL_UINT32(6000, rg_items_for(300 * K, 200 * K, 72 * K, 24 * K, 256, 6000));
    TEST_ASSERT_EQUAL_UINT32(256, rg_items_for(45 * K, 36 * K, 72 * K, 24 * K, 256, 6000));       /* rc4's heap */
    TEST_ASSERT_EQUAL_UINT32(64, rg_items_for(73 * K, 36 * K, 72 * K, 72 * K, 256, 6000));        /* what's above */
    TEST_ASSERT_EQUAL_UINT32(0, rg_items_for(26 * K, 20 * K, 72 * K, 24 * K, 256, 6000));         /* the floor */
    TEST_ASSERT_EQUAL_UINT32(0, rg_items_for(45 * K, 2 * K, 72 * K, 24 * K, 256, 6000));          /* no block */
    TEST_ASSERT_EQUAL_UINT32(0, rg_items_for(0, 0, 72 * K, 24 * K, 256, 6000));
}

static const uint8_t vec[] = {
    0x01, 0x64, 0x00, 0x00, 0x00, 0x03, 0x00,
    0x00, 0x00, 0xC0, 0x3F,  0x00, 0x00, 0x00, 0x00,  0x10, 0x00,
    0x00, 0x00, 0x10, 0xC0,  0x00, 0x00, 0x48, 0x42,  0x11, 0x01,
    0x00, 0x00, 0x40, 0x40,  0x00, 0x00, 0x00, 0x00,  0x00, 0xFF,
};

static void test_frame_layout_bytes(void)
{
    rg_item_t it[3] = { { 100, 1.5f, 0.0f, 0x10 }, { 101, -2.25f, 50.0f, 0x11 }, { 400, 3.0f, 0.0f, 0x00 } };
    uint8_t out[64];
    size_t n = rg_frame(it, 3, out, sizeof out);
    TEST_ASSERT_EQUAL_size_t(sizeof vec, n);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(vec, out, sizeof vec);
}

static void test_frame_seq_gap(void)
{
    rg_item_t it[2] = { { 7, 1, 0, 0 }, { 7 + 1000, 2, 0, 0 } };
    uint8_t out[64];
    TEST_ASSERT_EQUAL_size_t(7 + 20, rg_frame(it, 2, out, sizeof out));
    TEST_ASSERT_EQUAL_HEX8(0xFF, out[7 + 19]);             /* 255: a gap of 255 or more */
    TEST_ASSERT_EQUAL_size_t(0, rg_frame(it, 2, out, 20));  /* too small: nothing */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ring_overwrites_oldest);
    RUN_TEST(test_frame_layout_bytes);
    RUN_TEST(test_frame_seq_gap);
    RUN_TEST(test_zero_capacity_ring_is_safe);
    RUN_TEST(test_frame_from_ring_matches_frame);
    RUN_TEST(test_backlog_size_from_heap);
    return UNITY_END();
}
