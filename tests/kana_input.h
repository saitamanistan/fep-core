#ifndef FEP_TEST_KANA_INPUT_H
#define FEP_TEST_KANA_INPUT_H

#include <stddef.h>

/* Convert hiragana-only text to canonical romaji keystrokes.
 * Returns the output length, or 0 on an unmapped character or short buffer. */
size_t kana_to_romaji(const char *kana, char *out, size_t cap);

#endif /* FEP_TEST_KANA_INPUT_H */
