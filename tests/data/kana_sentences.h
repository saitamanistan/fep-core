#ifndef FEP_TEST_DATA_KANA_SENTENCES_H
#define FEP_TEST_DATA_KANA_SENTENCES_H

/* Hiragana-only corpus. tests/kana_input.c defines the canonical romaji
 * spelling used to turn each sentence into keystrokes. */
static const char *const KANA_SENTENCES[] = {
    "きょうはいいてんきですね",
    "がっこうにいきます",
    "にほんごをべんきょうします",
    "あしたはとうきょうにいきます",
    "しんぶんをよみます",
    "ともだちとあそびます",
    "でんしゃにのります",
    "かぜをひきました",
    "すしをたべたいです",
    "あめがふっています",
    "これはわたしのほんです",
    "まいにちにほんごをべんきょうします",
};

#define KANA_SENTENCE_COUNT \
    (sizeof KANA_SENTENCES / sizeof KANA_SENTENCES[0])

#endif /* FEP_TEST_DATA_KANA_SENTENCES_H */
