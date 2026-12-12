#include "test.h"

#include <string.h>

#include "core/fep.h"
#include "core/utf8.h"

typedef struct {
    const char *reading;
    const fep_char *candidate;
    size_t candidate_len;
    const fep_char *second; /* optional second candidate */
    size_t second_len;
} mock_entry;

typedef struct {
    const mock_entry *entries;
    size_t count;
} mock_dict;

static const fep_char C_KYOU[] = {0x4ECA, 0x65E5};             /* 今日 */
static const fep_char C_HA[] = {0x306F};                       /* は */
static const fep_char C_II[] = {0x826F, 0x3044};               /* 良い */
static const fep_char C_TENKI[] = {0x5929, 0x6C17};            /* 天気 */
static const fep_char C_KONNICHIWA[] = {0x4ECA, 0x65E5, 0x306F}; /* 今日は */
static const fep_char C_TOKYO[] = {0x6771, 0x4EAC};            /* 東京 */
static const fep_char C_TO[] = {0x3068};                       /* と */
static const fep_char C_TANAKA[] = {0x7530, 0x4E2D};           /* 田中 */
static const fep_char C_TANAKA2[] = {0x7530, 0x4EF2};          /* 田仲 */
static const fep_char C_TOKYO_TO[] = {0x6771, 0x4EAC, 0x3068}; /* 東京と */

static const mock_entry MOCK[] = {
    {"きょう", C_KYOU, 2, NULL, 0},
    {"は", C_HA, 1, NULL, 0},
    {"いい", C_II, 2, NULL, 0},
    {"てんき", C_TENKI, 2, NULL, 0},
    {"こんにちわ", C_KONNICHIWA, 3, NULL, 0},
    {"とうきょう", C_TOKYO, 2, NULL, 0},
    {"と", C_TO, 1, NULL, 0},
    {"たなか", C_TANAKA, 2, C_TANAKA2, 2},
};

static bool decode_utf8(const char *text, fep_char *out, size_t cap,
                        size_t *out_len)
{
    size_t n = fep_utf8_to_chars((const uint8_t *)text, strlen(text), out,
                                 cap);
    *out_len = n;
    return n > 0;
}

static const mock_entry *find_entry(const mock_dict *mock,
                                    const fep_char *reading, size_t len)
{
    size_t i;

    for (i = 0; i < mock->count; i++) {
        fep_char decoded[64];
        size_t decoded_len = 0;

        decode_utf8(mock->entries[i].reading, decoded,
                    sizeof decoded / sizeof decoded[0], &decoded_len);
        if (decoded_len == len &&
            memcmp(decoded, reading, len * sizeof(fep_char)) == 0) {
            return &mock->entries[i];
        }
    }
    return NULL;
}

static bool mock_contains(void *ctx, const fep_char *reading, size_t len)
{
    return find_entry(ctx, reading, len) != NULL;
}

static const fep_char *mock_candidate_at(void *ctx, const fep_char *reading,
                                         size_t len, size_t index,
                                         size_t *out_len)
{
    const mock_entry *entry = find_entry(ctx, reading, len);

    if (entry == NULL) {
        *out_len = 0;
        return NULL;
    }
    if (index == 0) {
        *out_len = entry->candidate_len;
        return entry->candidate;
    }
    if (index == 1 && entry->second != NULL) {
        *out_len = entry->second_len;
        return entry->second;
    }
    *out_len = 0;
    return NULL;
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

static void expect_text(const fep_result *result, const fep_char *expected,
                        size_t expected_len, const char *label)
{
    size_t i;

    if (result->committed_len != expected_len) {
        fprintf(stderr, "FAIL fep %s: expected %zu chars, got %zu\n", label,
                expected_len, result->committed_len);
        test_failures++;
        return;
    }
    for (i = 0; i < expected_len; i++) {
        if (result->committed[i] != expected[i]) {
            fprintf(stderr,
                    "FAIL fep %s at %zu: expected U+%04X, got U+%04X\n",
                    label, i, (unsigned)expected[i],
                    (unsigned)result->committed[i]);
            test_failures++;
            return;
        }
    }
}

static void test_konnichiwa(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "konnichiwa");
    result = press(&f, FEP_KEY_SPACE);

    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(5, f.convert_len);
    TEST_ASSERT(result.committed_len == 0);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_KONNICHIWA, 3, "konnichiwa");
    TEST_ASSERT(f.state == FEP_IDLE);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);
}

static void test_two_span_combined(void)
{
    static const fep_char KANA_KYOU[] = {0x304D, 0x3087, 0x3046};
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyouha");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);
    TEST_ASSERT_EQ_SIZE(1, f.lookahead_len);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_KONNICHIWA, 3, "kyouha combined");
    TEST_ASSERT(f.state == FEP_IDLE);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);

    /* Sanity: Esc leaves the raw kana in the buffer. */
    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyou");
    (void)press(&f, FEP_KEY_SPACE);
    (void)press(&f, FEP_KEY_ESC);
    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_KYOU, 3, "esc raw kana");
}

static void test_toukyouto(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "toukyouto");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(6, f.convert_len);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_TOKYO_TO, 3, "toukyouto combined");
    TEST_ASSERT(f.state == FEP_IDLE);
}

static void test_backspace_and_unknown(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "ka");
    TEST_ASSERT_EQ_SIZE(1, f.input_len);
    (void)press(&f, FEP_KEY_BACKSPACE);
    TEST_ASSERT(f.state == FEP_IDLE);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);

    type_text(&f, "k");
    TEST_ASSERT_EQ_SIZE(1, f.romaji.pending_len);
    (void)press(&f, FEP_KEY_BACKSPACE);
    TEST_ASSERT(f.state == FEP_IDLE);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);
    TEST_ASSERT_EQ_SIZE(0, f.romaji.pending_len);

    type_text(&f, "q");
    result = press(&f, FEP_KEY_ENTER);
    TEST_ASSERT_EQ_SIZE(1, result.committed_len);
    TEST_ASSERT(result.committed[0] == 'q');
    TEST_ASSERT(f.state == FEP_IDLE);
}

static void test_name_conversion(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "tanaka");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(3, f.convert_len);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_TANAKA, 2, "tanaka");
    TEST_ASSERT(f.state == FEP_IDLE);
}

static void test_arrow_shrink_and_next_bunsetsu(void)
{
    static const fep_char KANA_HA[] = {0x306F};
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyouha");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);

    (void)press(&f, FEP_KEY_LEFT);
    TEST_ASSERT_EQ_SIZE(3, f.convert_len);

    /* Enter commits 今日 and moves to the next bunsetsu (は). A lone particle
     * stays as kana input, so the state is INPUT rather than CONVERT. */
    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_KYOU, 2, "shrink first");
    TEST_ASSERT(f.state == FEP_INPUT);
    TEST_ASSERT_EQ_SIZE(1, f.input_len);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_HA, 1, "shrink second");
    TEST_ASSERT(f.state == FEP_IDLE);

    /* Extending again returns to the full composition. */
    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyouha");
    (void)press(&f, FEP_KEY_SPACE);
    (void)press(&f, FEP_KEY_LEFT);
    (void)press(&f, FEP_KEY_RIGHT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);
    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_KONNICHIWA, 3, "extend back");
}

static void test_longer_exact_beats_particle_split(void)
{
    static const fep_char C_TANA[] = {0x68DA};  /* 棚 */
    static const fep_char C_KA[] = {0x868A};    /* 蚊 */
    static const mock_entry entries[] = {
        {"たなか", C_TANAKA, 2, C_TANAKA2, 2},
        {"たな", C_TANA, 1, NULL, 0},
        {"か", C_KA, 1, NULL, 0},
    };
    mock_dict mock = {entries, sizeof entries / sizeof entries[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "tanaka");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(3, f.convert_len); /* たなか, not たな+か */

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, C_TANAKA, 2, "tanaka exact");
}

static void test_okurigana(void)
{
    static const fep_char C_KAKU[] = {0x66F8};   /* 書 */
    static const fep_char C_YOMU[] = {0x8AAD};   /* 読 */
    static const fep_char C_IKU[] = {0x884C};    /* 行 */
    static const fep_char C_IKI[] = {0x606F};    /* 息 */
    static const mock_entry entries[] = {
        {"かk", C_KAKU, 1, NULL, 0},
        {"よm", C_YOMU, 1, NULL, 0},
        {"いk", C_IKU, 1, NULL, 0},
        {"いきm", C_IKI, 1, NULL, 0},
    };
    mock_dict mock = {entries, sizeof entries / sizeof entries[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kaku");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    result = press(&f, FEP_KEY_ENTER);
    {
        static const fep_char expected[] = {0x66F8, 0x304F}; /* 書く */
        expect_text(&result, expected, 2, "kaku okurigana");
    }

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "yomu");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(2, f.convert_len);
    result = press(&f, FEP_KEY_ENTER);
    {
        static const fep_char expected[] = {0x8AAD, 0x3080}; /* 読む */
        expect_text(&result, expected, 2, "yomu okurigana");
    }

    /* Verb + auxiliary: the span stops before ます, so いきます -> 行き + ます.
     * The dictionary also has いきm (息), which must not win. */
    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "ikimasu");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(2, f.convert_len);
    result = press(&f, FEP_KEY_ENTER);
    {
        static const fep_char expected[] = {0x884C, 0x304D}; /* 行き */
        expect_text(&result, expected, 2, "ikimasu okurigana");
    }
    TEST_ASSERT(f.state == FEP_INPUT);
    result = press(&f, FEP_KEY_ENTER);
    {
        static const fep_char expected[] = {0x307E, 0x3059}; /* ます */
        expect_text(&result, expected, 2, "ikimasu auxiliary");
    }
}

static void test_punctuation(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;
    static const fep_char expected[] = {0x3042, 0x3001, 0x3002, 0xFF1F,
                                        0xFF01};

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "a,.?!");
    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, expected, sizeof expected / sizeof expected[0],
                "punctuation");
}

static void test_kana_first_candidate(void)
{
    static const fep_char C_TAI[] = {0x4F53};              /* 体 */
    static const fep_char KANA_TAI[] = {0x305F, 0x3044};   /* たい */
    static const fep_char KANA_DESU[] = {0x3067, 0x3059};  /* です */
    static const mock_entry entries[] = {
        {"たい", C_TAI, 1, NULL, 0},
    };
    mock_dict mock = {entries, sizeof entries / sizeof entries[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "taidesu");
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(2, f.convert_len);

    /* たい is a kana-preferred word: the reading is candidate 1. */
    TEST_ASSERT(f.candidate_len == 2 && f.candidate[0] == KANA_TAI[0]);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_TAI, 2, "taidesu kana candidate");

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_DESU, 2, "taidesu auxiliary");
}

static void test_punctuation_boundary(void)
{
    static const fep_char KUTEN[] = {0x3002}; /* 。 */
    static const fep_char KANA_HA[] = {0x306F};
    static const fep_char KANA_KYOU[] = {0x304D, 0x3087, 0x3046};
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyou.ha");

    /* The conversion span stops before the punctuation. */
    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(3, f.convert_len);

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_KYOU, 3, "boundary first");
    TEST_ASSERT(f.state == FEP_INPUT);
    TEST_ASSERT_EQ_SIZE(2, f.input_len); /* punctuation + ha */

    /* Space commits the leading punctuation and moves on. */
    result = press(&f, FEP_KEY_SPACE);
    expect_text(&result, KUTEN, 1, "boundary punctuation");

    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_HA, 1, "boundary tail");
}

static void test_resize_research(void)
{
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;

    fep_init(&f, &dict);
    toggle(&f);
    type_text(&f, "kyouhaa"); /* きょうはあ */

    (void)press(&f, FEP_KEY_SPACE);
    TEST_ASSERT(f.state == FEP_CONVERT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);
    TEST_ASSERT(f.candidate_len == 3); /* 今日は */

    /* Extending past the dictionary match re-searches; with no hit the span
     * grows and 無変換 (the kana surface) becomes candidate 1. */
    (void)press(&f, FEP_KEY_RIGHT);
    TEST_ASSERT_EQ_SIZE(5, f.convert_len);
    TEST_ASSERT(f.candidate_len == 5); /* きょうはあ */

    /* Shrinking re-searches at each length. */
    (void)press(&f, FEP_KEY_LEFT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);
    TEST_ASSERT(f.candidate_len == 3); /* 今日は */

    (void)press(&f, FEP_KEY_LEFT);
    TEST_ASSERT_EQ_SIZE(3, f.convert_len);
    TEST_ASSERT(f.candidate_len == 2 && f.candidate[0] == C_KYOU[0]);

    /* Back to 4 restores the composition. */
    (void)press(&f, FEP_KEY_RIGHT);
    TEST_ASSERT_EQ_SIZE(4, f.convert_len);
    TEST_ASSERT(f.candidate_len == 3);
}

static void test_toggle_off(void)
{
    static const fep_char KANA_A[] = {0x3042};
    mock_dict mock = {MOCK, sizeof MOCK / sizeof MOCK[0]};
    fep_dict dict = {mock_contains, mock_candidate_at, &mock};
    fep f;
    fep_result result;

    fep_init(&f, &dict);
    toggle(&f);
    TEST_ASSERT(f.state == FEP_IDLE);
    type_text(&f, "a");
    TEST_ASSERT_EQ_SIZE(1, f.input_len);

    toggle(&f);
    TEST_ASSERT(f.state == FEP_OFF);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);

    type_text(&f, "a");
    TEST_ASSERT(f.state == FEP_OFF);
    TEST_ASSERT_EQ_SIZE(0, f.input_len);

    toggle(&f);
    type_text(&f, "a");
    result = press(&f, FEP_KEY_ENTER);
    expect_text(&result, KANA_A, 1, "toggle off/on");
}

void test_fep(void)
{
    test_konnichiwa();
    test_two_span_combined();
    test_arrow_shrink_and_next_bunsetsu();
    test_longer_exact_beats_particle_split();
    test_okurigana();
    test_punctuation();
    test_kana_first_candidate();
    test_resize_research();
    test_punctuation_boundary();
    test_toukyouto();
    test_name_conversion();
    test_backspace_and_unknown();
    test_toggle_off();
}
