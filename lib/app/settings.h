/* Power-on settings: what the meter remembers across power cycles.
 *
 * Packed into a small versioned record and kept by lib/store. Unpacking
 * validates every field, so a record from an older layout or a corrupt one
 * degrades to defaults field by field rather than failing as a whole.
 * Saving is debounced (SETTINGS_SAVE_DELAY_MS after the last change) so that
 * stepping through ranges does not spend flash erase cycles.
 */
#ifndef APP_SETTINGS_H
#define APP_SETTINGS_H

#include <stddef.h>
#include <stdint.h>

#include "settings_record_map.h"

#define SETTINGS_VERSION        1
/* The record has 56 legacy preference bytes followed by shared bytes allocated
 * explicitly in lib/app/settings_record.map (SETTINGS_EXTRA_BYTES and
 * SETTINGS_FULL_LEN come from the generated settings_record_map.h).  It lives
 * in a 256 byte store slot (the store's records are 128, 256 or 512 bytes).
 * The version stays 1: length tells older layouts apart, so an older record
 * still loads (and its missing bytes stay at their defaults). */
#define SETTINGS_RECORD_SIZE   256
#define SETTINGS_MAX_LEN      240    /* = the payload of a 256 byte record */
#define SETTINGS_PREFS_LEN     56    /* legacy preferences, bytes 0..55 */
#define SETTINGS_OLD_SHELF_LEN 232   /* 0.2.6-rc1 eight-shelf layout; skipped by length */
#define SETTINGS_SAVE_DELAY_MS 3000u

struct app;   /* app_t */

/* Put the map's defaults into a's shared bytes. */
void   settings_defaults(struct app *a);
/* Returns the packed length. */
size_t settings_pack(const struct app *a, uint8_t *buf, size_t cap);
/* Apply a packed record; fields that fail validation are left as they are. */
void   settings_apply(struct app *a, const uint8_t *buf, size_t len, uint16_t version);

/* The shared region helpers, exposed separately so tests can exercise a
 * non-empty map without changing the generated layout.  pack copies
 * extra[0..cap-1] into record bytes 56.. up to len; apply copies the bytes
 * a record of `len` contains back into extra, leaving the rest alone.  The
 * old 232-byte eight-shelf card is skipped entirely. */
size_t settings_extra_pack(const uint8_t *extra, size_t cap, uint8_t *buf, size_t len);
size_t settings_extra_apply(uint8_t *extra, size_t cap, const uint8_t *buf, size_t len);

#endif
