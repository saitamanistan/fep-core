#ifndef FEP_HAL_SKK_DICT_H
#define FEP_HAL_SKK_DICT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "core/dict.h"

/* Max blocks we keep resident. L at 128 lines/block needs 1448. */
#define SKK_MAX_BLOCKS 4096
#define SKK_MAX_KEY_BYTES 255

typedef struct {
    FILE *data;
    unsigned char *first_index; /* 256 * 4, owned static buffer */
    unsigned char *blocks;      /* block_count * 40 */
    unsigned long block_count;
    unsigned long entry_count;
    unsigned long block_lines;
} skk_dict;

/* Opens the data file and its separate .idx index file.
 * Only the index is kept in memory; the data file is seeked per lookup. */
bool skk_dict_open(skk_dict *dict, const char *data_path, const char *index_path);
void skk_dict_close(skk_dict *dict);

const fep_char *skk_dict_candidate_at(void *ctx, const fep_char *reading,
                                      size_t len, size_t index,
                                      size_t *out_len);

/* Fills both callbacks and a context for core use. */
void skk_dict_bind(skk_dict *dict, fep_dict *out);

#endif /* FEP_HAL_SKK_DICT_H */
