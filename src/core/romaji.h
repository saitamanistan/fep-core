#ifndef FEP_ROMAJI_H
#define FEP_ROMAJI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/fep_types.h"

/* Longest romaji sequence we need to buffer ("xtsu", "ltsu", ...). */
#define ROMAJI_PENDING_MAX 7

typedef struct {
    char pending[ROMAJI_PENDING_MAX + 1];
    uint8_t pending_len;
} romaji_state;

void romaji_init(romaji_state *st);

/* Feed one lowercase ASCII letter. Writes up to `cap` kana code points and
 * returns how many were written. State advances even when cap is smaller than
 * the number of kana produced. */
size_t romaji_feed(romaji_state *st, char c, fep_char *out, size_t cap);

/* Flush an unfinished sequence (e.g. "n" -> ん, "k" -> 'k'). */
size_t romaji_flush(romaji_state *st, fep_char *out, size_t cap);

/* Pending romaji shown at the end of the input line ("" when empty). */
const char *romaji_pending(const romaji_state *st);

/* True when `s` is a prefix of some romaji sequence, or an exact sequence.
 * Used to decide whether an uppercase letter + next lowercase forms kana. */
bool romaji_is_prefix(const char *s);

#endif /* FEP_ROMAJI_H */
