/* TLS's own memory (issue #53): tlsarena.h. */
#include "tlsarena.h"

#include <string.h>

static bool in_arena(const ta_t *t, const void *p)
{
    return t->lo && (const uint8_t *)p >= t->lo && (const uint8_t *)p < t->hi;
}

void *ta_calloc(ta_t *t, size_t n, size_t size)
{
    if (size && n > SIZE_MAX / size) return NULL;
    size_t b = n * size;
    if (!b) b = 1;                              /* a pointer that can be freed, as calloc(0) */
    void *p = t->a_alloc ? t->a_alloc(t->ctx, b) : NULL;
    if (p && t->a_free_size) {
        size_t f = t->a_free_size(t->ctx);
        if (f < t->low) t->low = f;
    }
    if (!p && (p = t->h_alloc(b)) != NULL && t->a_alloc) {
        t->spills++;
        if (b > t->spill_max) t->spill_max = (uint32_t)b;
    }
    if (p) memset(p, 0, b);
    return p;
}

void ta_free(ta_t *t, void *p)
{
    if (!p) return;
    if (in_arena(t, p)) t->a_free(t->ctx, p);
    else t->h_free(p);
}

void ta_watch(ta_t *t)
{
    t->low = t->a_free_size ? t->a_free_size(t->ctx) : 0;
}

bool ta_room(bool tls, size_t heap_largest, size_t arena_largest, size_t buf, size_t tls_need)
{
    if (!tls) return heap_largest >= buf || arena_largest >= buf;
    if (arena_largest >= tls_need + buf || heap_largest >= tls_need + buf) return true;
    return (arena_largest >= tls_need && heap_largest >= buf)
        || (heap_largest >= tls_need && arena_largest >= buf);
}
