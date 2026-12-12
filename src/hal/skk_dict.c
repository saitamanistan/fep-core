#include "hal/skk_dict.h"

#include <stdlib.h>
#include <string.h>

#include "core/utf8.h"

#define HEADER_SIZE 32
#define FIRST_INDEX_ENTRIES 256
#define FIRST_INDEX_ENTRY_SIZE 4
#define BLOCK_ENTRY_SIZE 40
#define BLOCK_KEY_BYTES 31
#define LINE_MAX_BYTES 2048
#define FORWARD_SCAN_BLOCKS 64

static unsigned char first_index_storage[FIRST_INDEX_ENTRIES *
                                        FIRST_INDEX_ENTRY_SIZE];
static unsigned char block_storage[SKK_MAX_BLOCKS * BLOCK_ENTRY_SIZE];
static char key_buffer[SKK_MAX_KEY_BYTES + 1];
static char line_buffer[LINE_MAX_BYTES];
static fep_char candidate_buffer[128];

static unsigned int read_u16(const unsigned char *p)
{
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8);
}

static unsigned long read_u32(const unsigned char *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) |
           ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24);
}

static const unsigned char *block_entry(const skk_dict *dict,
                                        unsigned long index)
{
    return dict->blocks + index * BLOCK_ENTRY_SIZE;
}

bool skk_dict_open(skk_dict *dict, const char *data_path,
                   const char *index_path)
{
    unsigned char header[HEADER_SIZE];
    FILE *index;
    unsigned long first_size;
    unsigned long block_size;
    unsigned long data_size;

    memset(dict, 0, sizeof *dict);
    index = fopen(index_path, "rb");
    if (index == NULL) {
        return false;
    }
    if (fread(header, 1, sizeof header, index) != sizeof header ||
        memcmp(header, "FEPI", 4) != 0) {
        fclose(index);
        return false;
    }

    dict->block_lines = read_u16(header + 6);
    dict->block_count = read_u32(header + 12);
    dict->entry_count = read_u32(header + 16);
    data_size = read_u32(header + 20);
    first_size = read_u32(header + 24);
    block_size = read_u32(header + 28);

    if (dict->block_count > SKK_MAX_BLOCKS ||
        first_size != sizeof first_index_storage ||
        block_size != dict->block_count * BLOCK_ENTRY_SIZE) {
        fclose(index);
        return false;
    }
    if (fread(first_index_storage, 1, first_size, index) != first_size ||
        fread(block_storage, 1, block_size, index) != block_size) {
        fclose(index);
        return false;
    }
    fclose(index);

    dict->data = fopen(data_path, "rb");
    if (dict->data == NULL) {
        return false;
    }
    if (fseek(dict->data, 0, SEEK_END) != 0 ||
        (unsigned long)ftell(dict->data) != data_size) {
        fclose(dict->data);
        dict->data = NULL;
        return false;
    }

    dict->first_index = first_index_storage;
    dict->blocks = block_storage;
    return true;
}

void skk_dict_close(skk_dict *dict)
{
    if (dict->data != NULL) {
        fclose(dict->data);
        dict->data = NULL;
    }
    dict->first_index = NULL;
    dict->blocks = NULL;
    dict->block_count = 0;
}

static size_t reading_to_utf8(const fep_char *reading, size_t len,
                              char *out, size_t cap)
{
    size_t i;
    size_t n = 0;

    for (i = 0; i < len; i++) {
        size_t written = fep_utf8_encode(reading[i], (uint8_t *)out + n,
                                         cap - n);
        if (written == 0) {
            return 0;
        }
        n += written;
    }
    out[n] = '\0';
    return n;
}

static void first_block_range(const skk_dict *dict, unsigned char first_byte,
                              unsigned long *begin, unsigned long *end)
{
    unsigned long start =
        read_u16(dict->first_index + first_byte * FIRST_INDEX_ENTRY_SIZE);
    unsigned long count = read_u16(dict->first_index +
                                   first_byte * FIRST_INDEX_ENTRY_SIZE + 2);

    *begin = start;
    *end = start + count;
}

/* Returns the last block that cannot be after the target. Because the stored
 * key is a truncated prefix, blocks sharing that prefix are treated as "before"
 * and the caller scans forward from here. */
static unsigned long locate_block(const skk_dict *dict, const char *target,
                                 unsigned long begin, unsigned long end)
{
    unsigned long lo = begin;
    unsigned long hi = end;
    unsigned long best = begin;
    size_t target_len = strlen(target);

    while (lo < hi) {
        unsigned long mid = lo + (hi - lo) / 2;
        const unsigned char *entry = block_entry(dict, mid);
        size_t hint_len = entry[0];
        const char *hint = (const char *)(entry + 1);
        size_t n = hint_len < target_len ? hint_len : target_len;
        int cmp = memcmp(hint, target, n);

        if (cmp < 0 || (cmp == 0 && hint_len < target_len)) {
            best = mid;
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return best;
}

/* Reads one line, skipping comment lines. Returns NULL at block end. */
static char *read_line(skk_dict *dict, unsigned long *remaining)
{
    while (*remaining > 0) {
        if (fgets(line_buffer, sizeof line_buffer, dict->data) == NULL) {
            return NULL;
        }
        (*remaining)--;
        if (line_buffer[0] == ';') {
            continue;
        }
        return line_buffer;
    }
    return NULL;
}

static bool parse_key(const char *line, char *key, size_t cap)
{
    const char *space = strchr(line, ' ');
    size_t len;

    if (space == NULL) {
        return false;
    }
    len = (size_t)(space - line);
    if (len == 0 || len >= cap) {
        return false;
    }
    memcpy(key, line, len);
    key[len] = '\0';
    return true;
}

static size_t parse_candidate(const char *line, size_t index, fep_char *out,
                              size_t cap)
{
    const char *p = strchr(line, '/');
    size_t seen = 0;

    if (p == NULL) {
        return 0;
    }
    p++;
    while (*p != '\0') {
        const char *end = p;

        while (*end != '\0' && *end != '/' && *end != '\r' && *end != '\n') {
            end++;
        }
        {
            const char *stop = p;
            while (stop < end && *stop != ';') {
                stop++;
            }
            if (stop > p) {
                if (seen == index) {
                    return fep_utf8_to_chars((const uint8_t *)p,
                                             (size_t)(stop - p), out, cap);
                }
                seen++;
            }
        }
        if (*end == '\0') {
            break;
        }
        p = end + 1;
    }
    return 0;
}

/* Searches a window of blocks for the exact key and returns its line. */
static const char *find_key_line(skk_dict *dict, const char *target)
{
    unsigned char first_byte = (unsigned char)target[0];
    unsigned long begin;
    unsigned long end;
    unsigned long center;
    unsigned long from;
    unsigned long to;
    unsigned long i;

    first_block_range(dict, first_byte, &begin, &end);
    if (begin == end) {
        return NULL;
    }

    center = locate_block(dict, target, begin, end);
    from = center;
    to = center + FORWARD_SCAN_BLOCKS;
    if (to > end) {
        to = end;
    }

    for (i = from; i < to; i++) {
        unsigned long remaining = read_u16(block_entry(dict, i) + 36);
        const unsigned char *entry = block_entry(dict, i);

        if (fseek(dict->data, (long)read_u32(entry + 32), SEEK_SET) != 0) {
            return NULL;
        }
        for (;;) {
            char *line = read_line(dict, &remaining);
            char key[SKK_MAX_KEY_BYTES + 1];

            if (line == NULL) {
                break;
            }
            if (!parse_key(line, key, sizeof key)) {
                continue;
            }
            if (strcmp(key, target) == 0) {
                return line;
            }
            if (strcmp(key, target) > 0) {
                break;
            }
        }
    }
    return NULL;
}

bool skk_dict_contains(void *ctx, const fep_char *reading, size_t len)
{
    size_t candidate_len = 0;

    return skk_dict_candidate_at(ctx, reading, len, 0, &candidate_len) != NULL;
}

const fep_char *skk_dict_candidate_at(void *ctx, const fep_char *reading,
                                      size_t len, size_t index,
                                      size_t *out_len)
{
    skk_dict *dict = ctx;
    size_t key_len;
    const char *line;

    *out_len = 0;
    if (dict == NULL || dict->data == NULL || len == 0) {
        return NULL;
    }
    key_len = reading_to_utf8(reading, len, key_buffer, sizeof key_buffer);
    if (key_len == 0) {
        return NULL;
    }
    line = find_key_line(dict, key_buffer);
    if (line == NULL) {
        return NULL;
    }
    *out_len = parse_candidate(line, index, candidate_buffer,
                               sizeof candidate_buffer /
                                   sizeof candidate_buffer[0]);
    if (*out_len == 0) {
        return NULL;
    }
    return candidate_buffer;
}

void skk_dict_bind(skk_dict *dict, fep_dict *out)
{
    out->contains = skk_dict_contains;
    out->candidate_at = skk_dict_candidate_at;
    out->ctx = dict;
}
