#include "hal/demo_dict.h"

#include <string.h>

#include "core/fep.h"
#include "core/utf8.h"

const demo_dict_entry DEMO_DICT_ENTRIES[] = {
    {"きょう", "今日"},
    {"は", "は"},
    {"いい", "良い"},
    {"てんき", "天気"},
    {"こんにちわ", "今日は"},
    {"とうきょう", "東京"},
    {"と", "と"},
    {"がっこう", "学校"},
    {"に", "に"},
    {"いきます", "行きます"},
    {"にほん", "日本"},
    {"ご", "ご"},
    {"べんきょう", "勉強"},
    {"します", "します"},
    {"を", "を"},
    {"よみます", "読みます"},
    {"しんぶん", "新聞"},
    {"ともだち", "友達"},
    {"あそびます", "遊びます"},
    {"でんしゃ", "電車"},
    {"のります", "乗ります"},
    {"かぜ", "風邪"},
    {"ひきました", "ひきました"},
    {"すし", "寿司"},
    {"たべたい", "食べたい"},
    {"です", "です"},
    {"ね", "ね"},
    {"あめ", "雨"},
    {"ふっています", "降っています"},
    {"これ", "これ"},
    {"わたし", "私"},
    {"の", "の"},
    {"ほん", "本"},
    {"まいにち", "毎日"},

    /* common surnames (SKK-JISYO.M has these readings) */
    {"たなか", "田中"},
    {"すずき", "鈴木"},
    {"さとう", "佐藤"},
    {"たかはし", "高橋"},
    {"わたなべ", "渡辺"},
    {"いとう", "伊藤"},
    {"やまだ", "山田"},
    {"なかむら", "中村"},
    {"こばやし", "小林"},
    {"かとう", "加藤"},
    {"やまもと", "山本"},
    {"まつもと", "松本"},
    {"いのうえ", "井上"},
    {"きむら", "木村"},
    {"はやし", "林"},
    {"いけだ", "池田"},
    {"おかだ", "岡田"},
    {"ささき", "佐々木"},
    {"なかじま", "中島"},
    {"こんどう", "近藤"},
    {"いしかわ", "石川"},
    {"まえだ", "前田"},
    {"ふじた", "藤田"},
    {"ごとう", "後藤"},
};

const size_t DEMO_DICT_COUNT =
    sizeof DEMO_DICT_ENTRIES / sizeof DEMO_DICT_ENTRIES[0];

const demo_dict_entry *demo_dict_find(const fep_char *reading, size_t len)
{
    size_t i;

    for (i = 0; i < DEMO_DICT_COUNT; i++) {
        fep_char decoded[64];
        size_t decoded_len = fep_utf8_to_chars(
            (const uint8_t *)DEMO_DICT_ENTRIES[i].reading,
            strlen(DEMO_DICT_ENTRIES[i].reading), decoded,
            sizeof decoded / sizeof decoded[0]);

        if (decoded_len == len &&
            memcmp(decoded, reading, len * sizeof(fep_char)) == 0) {
            return &DEMO_DICT_ENTRIES[i];
        }
    }
    return NULL;
}

bool demo_dict_contains(void *ctx, const fep_char *reading, size_t len)
{
    (void)ctx;
    return demo_dict_find(reading, len) != NULL;
}

const fep_char *demo_dict_candidate_at(void *ctx, const fep_char *reading,
                                       size_t len, size_t index,
                                       size_t *out_len)
{
    static fep_char buffer[FEP_CANDIDATE_MAX_CHARS];
    const demo_dict_entry *entry = demo_dict_find(reading, len);
    size_t n;

    (void)ctx;
    if (entry == NULL || index > 0) {
        *out_len = 0;
        return NULL;
    }

    n = fep_utf8_to_chars((const uint8_t *)entry->candidate,
                          strlen(entry->candidate), buffer,
                          sizeof buffer / sizeof buffer[0]);
    *out_len = n;
    return buffer;
}
