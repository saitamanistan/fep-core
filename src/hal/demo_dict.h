#ifndef FEP_HAL_DEMO_DICT_H
#define FEP_HAL_DEMO_DICT_H

#include <stdbool.h>
#include <stddef.h>

#include "core/dict.h"
#include "core/fep_types.h"

/* Demo-only, in-memory dictionary. This is NOT the production loader: the
 * real adapter keeps only indexes resident and reads blocks from disk. */
typedef struct {
    const char *reading;
    const char *candidate;
} demo_dict_entry;

extern const demo_dict_entry DEMO_DICT_ENTRIES[];
extern const size_t DEMO_DICT_COUNT;

const demo_dict_entry *demo_dict_find(const fep_char *reading, size_t len);
bool demo_dict_contains(void *ctx, const fep_char *reading, size_t len);
const fep_char *demo_dict_candidate_at(void *ctx, const fep_char *reading,
                                       size_t len, size_t index,
                                       size_t *out_len);

#endif /* FEP_HAL_DEMO_DICT_H */
