/* See ring.h. */
#include "ring.h"

#include <string.h>

void rg_init(rg_t *r, rg_item_t *mem, uint32_t cap)
{
    r->mem = mem;
    r->cap = cap;
    r->head = r->count = 0;
}

/* A ring with no memory (cap 0: the backlog is off) drops every reading. */
void rg_push(rg_t *r, const rg_item_t *it)
{
    if (!r->cap || !r->mem) return;
    r->mem[r->head] = *it;
    r->head = (r->head + 1) % r->cap;
    if (r->count < r->cap) r->count++;
}

uint32_t rg_count(const rg_t *r) { return r->count; }

bool rg_at(const rg_t *r, uint32_t i, rg_item_t *out)
{
    if (i >= r->count || !r->cap) return false;
    *out = r->mem[(r->head + r->cap - r->count + i) % r->cap];
    return true;
}

static uint8_t *u32le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
    return p + 4;
}

static uint8_t *f32le(uint8_t *p, float f)
{
    uint32_t v;
    memcpy(&v, &f, 4);
    return u32le(p, v);
}

static uint8_t *put(uint8_t *p, const rg_item_t *it, const rg_item_t *prev)
{
    p = f32le(p, it->v);
    p = f32le(p, it->sec);
    *p++ = it->flags;
    uint32_t step = prev ? it->seq - prev->seq : 0;
    *p++ = (uint8_t)(step > 255 ? 255 : step);
    return p;
}

static uint8_t *head(uint8_t *p, uint32_t seq, uint16_t n)
{
    *p++ = 1;
    p = u32le(p, seq);
    *p++ = (uint8_t)n;
    *p++ = (uint8_t)(n >> 8);
    return p;
}

size_t rg_frame(const rg_item_t *it, uint16_t n, uint8_t *out, size_t cap)
{
    size_t need = RG_FRAME_HDR + (size_t)n * RG_FRAME_ITEM;
    if (cap < need) return 0;
    uint8_t *p = head(out, n ? it[0].seq : 0, n);
    for (uint16_t i = 0; i < n; i++) p = put(p, &it[i], i ? &it[i - 1] : NULL);
    return need;
}

size_t rg_frame_from(const rg_t *r, uint32_t first, uint16_t n, uint8_t *out, size_t cap)
{
    uint32_t have = first < r->count ? r->count - first : 0;
    if (n > have) n = (uint16_t)have;
    size_t need = RG_FRAME_HDR + (size_t)n * RG_FRAME_ITEM;
    if (cap < need) return 0;
    rg_item_t it, prev;
    uint8_t *p = out + RG_FRAME_HDR;
    for (uint16_t i = 0; i < n; i++) {
        rg_at(r, first + i, &it);
        if (!i) head(out, it.seq, n);
        p = put(p, &it, i ? &prev : NULL);
        prev = it;
    }
    if (!n) head(out, 0, 0);
    return need;
}

uint32_t rg_items_for(size_t free_b, size_t largest, size_t reserve, size_t floor_b, uint32_t min, uint32_t max)
{
    size_t room = free_b > reserve ? free_b - reserve : 0;
    if (room > largest) room = largest;
    size_t n = room / sizeof(rg_item_t);
    if (n > max) n = max;
    size_t want = (size_t)min * sizeof(rg_item_t);
    if (n < min && want <= largest && free_b >= want + floor_b) n = min;
    return (uint32_t)n;
}
