/* Recent readings, kept in RAM so a page that connects (or reloads) starts
 * with history, and the binary frame that carries readings to the page.
 *
 * Frame, little-endian: [u8 1][u32 seq of the first][u16 n], then per
 * reading [f32 value][f32 secondary][u8 flags][u8 seq step from the one
 * before (0 for the first; 255 means 255 or more: a gap)].
 */
#ifndef RING_H
#define RING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RG_FRAME_HDR  7
#define RG_FRAME_ITEM 10

typedef struct { uint32_t seq; float v, sec; uint8_t flags; } rg_item_t;
typedef struct { rg_item_t *mem; uint32_t cap, head, count; } rg_t;

void     rg_init(rg_t *r, rg_item_t *mem, uint32_t cap);   /* cap 0 (mem NULL): pushes are dropped */
void     rg_push(rg_t *r, const rg_item_t *it);
uint32_t rg_count(const rg_t *r);
bool     rg_at(const rg_t *r, uint32_t i, rg_item_t *out);      /* 0 = oldest */
/* Bytes written, or 0 if cap is too small for all n. */
size_t   rg_frame(const rg_item_t *items, uint16_t n, uint8_t *out, size_t cap);
/* The same frame straight from the ring: readings first.. (at most n, as
 * many as there are), no copy on the side. 0 if cap is too small. */
size_t   rg_frame_from(const rg_t *r, uint32_t first, uint16_t n, uint8_t *out, size_t cap);
/* The backlog's size from the heap at start (issue #49): what is above
 * reserve, in one block of largest, at most max. Below min, min anyway if
 * floor_b stays free; 0 only if even that can't be (the backlog is off). */
uint32_t rg_items_for(size_t free_b, size_t largest, size_t reserve, size_t floor_b, uint32_t min, uint32_t max);

#endif
