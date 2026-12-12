#ifndef FEP_DICT_H
#define FEP_DICT_H

#include <stdbool.h>
#include <stddef.h>

#include "core/fep_types.h"

/* Minimal dictionary interface used by the conversion core.
 *
 * `contains` reports whether `reading[0..len)` is a dictionary key.
 *
 * `candidate_at` returns the index-th candidate for a key, or NULL when the
 * key is missing or the index is past the end. The returned pointer is owned
 * by the dictionary and stays valid until the next dictionary call; the core
 * copies it immediately. A disk-backed adapter can return a pointer into its
 * block buffer.
 */
typedef struct {
    bool (*contains)(void *ctx, const fep_char *reading, size_t len);
    const fep_char *(*candidate_at)(void *ctx, const fep_char *reading,
                                    size_t len, size_t index,
                                    size_t *out_len);
    void *ctx;
} fep_dict;

#endif /* FEP_DICT_H */
