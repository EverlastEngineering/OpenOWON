/* TLS's own memory (issue #53). An HTTPS check takes about 32 KB of
 * mbedTLS buffers, much of it in one piece. Taken from the main heap, a
 * page connecting during a check left long-lived blocks in the middle of
 * the heap, and after two checks no block was big enough for a third
 * (bench, rc6: 70 KB free, the largest block 27 KB).
 *
 * So mbedTLS allocates from an arena of its own (release.c registers it
 * with mbedtls_platform_set_calloc_free): first from the arena, and from
 * the heap only when the arena is full, counted (spills) so the bench can
 * size it. A block goes back where its address says it came from, so
 * blocks mbedTLS took before the hooks were set still go to the heap.
 * The allocators are injected: ESP-IDF's multi_heap on the Link, a byte
 * array in the host tests. */
#ifndef TLSARENA_H
#define TLSARENA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void *(*a_alloc)(void *ctx, size_t n);      /* the arena: NULL when it has no room */
    void  (*a_free)(void *ctx, void *p);
    void  *ctx;
    const uint8_t *lo, *hi;                     /* the arena's bytes, [lo, hi) */
    void *(*h_alloc)(size_t n);                 /* the main heap */
    void  (*h_free)(void *p);
    uint32_t spills;                            /* allocations the arena couldn't take */
    uint32_t spill_max;                         /* the largest of them, bytes */
    size_t (*a_free_size)(void *ctx);           /* the arena's free bytes, or NULL */
    size_t   low;                               /* the least free since ta_watch (issue #55) */
} ta_t;

void *ta_calloc(ta_t *t, size_t n, size_t size);   /* zeroed; NULL if n * size overflows or nothing has room */
void  ta_free(ta_t *t, void *p);
/* A check starts: low from what the arena has free now. The arena's own
 * minimum counts from start, Wi-Fi's supplicant included (it uses mbedTLS
 * too): this is the check's. */
void  ta_watch(ta_t *t);

/* Is there memory to start a check or a download? buf is its own buffer
 * (the manifest's body, a download's chunk). Plain http:// needs only buf,
 * from either pool. https:// also needs tls_need in one block, in the
 * arena or the heap, with buf beside it. The rest of TLS's allocations are
 * smaller, and spill to the heap if the arena runs short. */
bool  ta_room(bool tls, size_t heap_largest, size_t arena_largest, size_t buf, size_t tls_need);

#endif
