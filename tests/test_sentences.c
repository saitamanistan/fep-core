#include "test.h"

#include <string.h>

#include "core/fep.h"
#include "core/utf8.h"
#include "data/kana_sentences.h"
#include "kana_input.h"

static bool no_contains(void *ctx, const fep_char *reading, size_t len)
{
    (void)ctx;
    (void)reading;
    (void)len;
    return false;
}

static void toggle(fep *f)
{
    fep_result result;
    fep_key key = {FEP_KEY_TOGGLE, 0};

    fep_handle_key(f, key, &result);
}

static void type_text(fep *f, const char *text)
{
    const char *p;

    for (p = text; *p != '\0'; p++) {
        fep_result result;
        fep_key key = {FEP_KEY_CHAR, *p};

        fep_handle_key(f, key, &result);
    }
}

static fep_result press(fep *f, fep_key_type type)
{
    fep_result result;
    fep_key key = {type, 0};

    fep_handle_key(f, key, &result);
    return result;
}

static bool same_text(const fep_char *text, size_t len,
                      const fep_char *expected, size_t expected_len)
{
    return len == expected_len &&
           memcmp(text, expected, len * sizeof(fep_char)) == 0;
}

void test_sentences(void)
{
    fep_dict dict = {no_contains, NULL, NULL};
    size_t total_kana = 0;
    size_t total_keys = 0;
    size_t max_kana = 0;
    size_t max_keys = 0;
    size_t i;

    for (i = 0; i < KANA_SENTENCE_COUNT; i++) {
        const char *sentence = KANA_SENTENCES[i];
        fep_char expected[128];
        size_t expected_len = fep_utf8_to_chars(
            (const uint8_t *)sentence, strlen(sentence), expected,
            sizeof expected / sizeof expected[0]);
        char keys[512];
        size_t key_len = kana_to_romaji(sentence, keys, sizeof keys);
        fep f;
        fep_result committed;

        if (key_len == 0) {
            fprintf(stderr, "FAIL sentence %zu: cannot transliterate \"%s\"\n",
                    i, sentence);
            test_failures++;
            continue;
        }

        fep_init(&f, &dict);
        toggle(&f);
        type_text(&f, keys);

        if (!same_text(f.input, f.input_len, expected, expected_len)) {
            fprintf(stderr,
                    "FAIL sentence %zu: kana buffer mismatch (\"%s\", "
                    "%zu keys)\n",
                    i, sentence, key_len);
            test_failures++;
        }

        committed = press(&f, FEP_KEY_ENTER);
        if (!same_text(committed.committed, committed.committed_len, expected,
                       expected_len)) {
            fprintf(stderr,
                    "FAIL sentence %zu: commit mismatch (\"%s\", %zu keys)\n",
                    i, sentence, key_len);
            test_failures++;
        }
        if (f.state != FEP_IDLE) {
            fprintf(stderr, "FAIL sentence %zu: state not IDLE after commit\n",
                    i);
            test_failures++;
        }

        total_kana += expected_len;
        total_keys += key_len;
        if (expected_len > max_kana) {
            max_kana = expected_len;
        }
        if (key_len > max_keys) {
            max_keys = key_len;
        }
    }

    printf("kana sentences: %zu cases, %zu kana, %zu keys, "
           "avg %.2f keys/kana, max %zu kana/%zu keys\n",
           KANA_SENTENCE_COUNT, total_kana, total_keys,
           total_kana == 0 ? 0.0
                           : (double)total_keys / (double)total_kana,
           max_kana, max_keys);
}
