#include "test.h"

#include <string.h>

#include "core/convert.h"
#include "core/utf8.h"

static const char *const MOCK_ENTRIES[] = {
    "きょう", "は", "いい", "てんき",
    "とうきょう", "と",
    "あい", "あ", "い",
    "かく", "が",
    "にほん", "ご", "べんきょう", "する",
    NULL
};

typedef struct {
    const char *const *entries;
} mock_dict;

static bool mock_contains(void *ctx, const fep_char *reading, size_t len)
{
    const mock_dict *mock = ctx;
    size_t i;

    for (i = 0; mock->entries[i] != NULL; i++) {
        fep_char decoded[64];
        size_t n = fep_utf8_to_chars((const uint8_t *)mock->entries[i],
                                     strlen(mock->entries[i]), decoded,
                                     sizeof decoded / sizeof decoded[0]);
        if (n == len &&
            memcmp(decoded, reading, n * sizeof(fep_char)) == 0) {
            return true;
        }
    }
    return false;
}

static void expect(const char *input, size_t first, size_t second,
                   bool matched)
{
    fep_char reading[64];
    size_t len = fep_utf8_to_chars((const uint8_t *)input, strlen(input),
                                   reading,
                                   sizeof reading / sizeof reading[0]);
    mock_dict mock = {MOCK_ENTRIES};
    fep_dict dict;
    dict.contains = mock_contains;
    dict.candidate_at = NULL;
    dict.ctx = &mock;
    fep_bunsetsu_span span = fep_bunsetsu_lookahead(&dict, reading, len);

    if (span.first_len != first || span.lookahead_len != second ||
        span.matched != matched) {
        fprintf(stderr,
                "FAIL bunsetsu \"%s\": got (%zu,%zu,%d), "
                "expected (%zu,%zu,%d)\n",
                input, span.first_len, span.lookahead_len, (int)span.matched,
                first, second, (int)matched);
        test_failures++;
    }
}

void test_convert(void)
{
    /* きょう + は (lookahead), total 4. */
    expect("きょうはいいてんき", 3, 1, true);
    /* とうきょう + と (lookahead), total 6. */
    expect("とうきょうと", 5, 1, true);
    /* あい is a word; tie with あ+い, longer first wins. */
    expect("あい", 2, 0, true);
    /* あい + かく, total 4. */
    expect("あいかく", 2, 2, true);
    /* かく + が, total 3. */
    expect("かくが", 2, 1, true);
    expect("かく", 2, 0, true);
    expect("とうきょう", 5, 0, true);

    /* No dictionary hit: consume one character. */
    expect("xyz", 1, 0, false);
    expect("ん", 1, 0, false);
    expect("", 0, 0, false);
}
