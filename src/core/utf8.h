#ifndef FEP_UTF8_H
#define FEP_UTF8_H

#include <stddef.h>
#include <stdint.h>

#include "core/fep_types.h"

/* Decode one code point from s. Returns bytes consumed (1..4), or 0 when
 * nbytes is 0. Malformed input yields FEP_CHAR_REPLACEMENT and consumes one
 * byte so callers always make progress. */
size_t fep_utf8_decode(const uint8_t *s, size_t nbytes, fep_char *out);

/* Encode one code point. Returns bytes written, or 0 if cap is too small. */
size_t fep_utf8_encode(fep_char c, uint8_t *out, size_t cap);

/* Decode at most cap code points. Returns the number written. */
size_t fep_utf8_to_chars(const uint8_t *s, size_t nbytes, fep_char *out,
                         size_t cap);

/* Number of code points in a byte buffer. */
size_t fep_utf8_count(const uint8_t *s, size_t nbytes);

/* Walk one code point forward/backward. Never moves outside [begin, end]. */
const uint8_t *fep_utf8_next(const uint8_t *s, const uint8_t *end);
const uint8_t *fep_utf8_prev(const uint8_t *begin, const uint8_t *cur);

#endif /* FEP_UTF8_H */
