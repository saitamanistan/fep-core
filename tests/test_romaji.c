#include "test.h"

#include <string.h>

#include "core/romaji.h"

static void check(const char *input, const fep_char *expected,
                  size_t expected_len)
{
    romaji_state st;
    fep_char out[64];
    size_t n = 0;
    size_t i;
    const char *p;

    romaji_init(&st);
    for (p = input; *p != '\0'; p++) {
        n += romaji_feed(&st, *p, out + n, sizeof out / sizeof out[0] - n);
    }
    n += romaji_flush(&st, out + n, sizeof out / sizeof out[0] - n);

    if (n != expected_len) {
        fprintf(stderr, "FAIL romaji \"%s\": expected %zu chars, got %zu\n",
                input, expected_len, n);
        test_failures++;
        return;
    }
    for (i = 0; i < expected_len; i++) {
        if (out[i] != expected[i]) {
            fprintf(stderr,
                    "FAIL romaji \"%s\" at %zu: expected U+%04X, got U+%04X\n",
                    input, i, (unsigned)expected[i], (unsigned)out[i]);
            test_failures++;
            return;
        }
    }
}

static void test_basic(void)
{
    static const fep_char vowels[] = {0x3042, 0x3044, 0x3046, 0x3048, 0x304A};
    static const fep_char k_row[] = {0x304B, 0x304D, 0x304F, 0x3051, 0x3053};
    static const fep_char s_row[] = {0x3055, 0x3057, 0x3059, 0x305B, 0x305D};
    static const fep_char t_row[] = {0x305F, 0x3061, 0x3064, 0x3066, 0x3068};
    static const fep_char n_row[] = {0x306A, 0x306B, 0x306C, 0x306D, 0x306E};
    static const fep_char h_row[] = {0x306F, 0x3072, 0x3075, 0x3078, 0x307B};
    static const fep_char m_row[] = {0x307E, 0x307F, 0x3080, 0x3081, 0x3082};
    static const fep_char y_row[] = {0x3084, 0x3086, 0x3088};
    static const fep_char r_row[] = {0x3089, 0x308A, 0x308B, 0x308C, 0x308D};
    static const fep_char w_row[] = {0x308F, 0x3092};
    static const fep_char g_row[] = {0x304C, 0x304E, 0x3050, 0x3052, 0x3054};
    static const fep_char z_row[] = {0x3056, 0x3058, 0x305A, 0x305C, 0x305E};
    static const fep_char d_row[] = {0x3060, 0x3062, 0x3065, 0x3067, 0x3069};
    static const fep_char b_row[] = {0x3070, 0x3073, 0x3076, 0x3079, 0x307C};
    static const fep_char p_row[] = {0x3071, 0x3074, 0x3077, 0x307A, 0x307D};

    check("aiueo", vowels, sizeof vowels / sizeof vowels[0]);
    check("kakikukeko", k_row, sizeof k_row / sizeof k_row[0]);
    check("sashisuseso", s_row, sizeof s_row / sizeof s_row[0]);
    check("tachitsuteto", t_row, sizeof t_row / sizeof t_row[0]);
    check("naninuneno", n_row, sizeof n_row / sizeof n_row[0]);
    check("hahifuheho", h_row, sizeof h_row / sizeof h_row[0]);
    check("mamimumemo", m_row, sizeof m_row / sizeof m_row[0]);
    check("yayuyo", y_row, sizeof y_row / sizeof y_row[0]);
    check("rarirurero", r_row, sizeof r_row / sizeof r_row[0]);
    check("gagigugego", g_row, sizeof g_row / sizeof g_row[0]);
    check("zazizuzezo", z_row, sizeof z_row / sizeof z_row[0]);
    check("dadidudedo", d_row, sizeof d_row / sizeof d_row[0]);
    check("babibubebo", b_row, sizeof b_row / sizeof b_row[0]);
    check("papipupepo", p_row, sizeof p_row / sizeof p_row[0]);
    check("wawo", w_row, sizeof w_row / sizeof w_row[0]);
}

static void test_variants(void)
{
    static const fep_char shi[] = {0x3057};
    static const fep_char chi[] = {0x3061};
    static const fep_char tsu[] = {0x3064};
    static const fep_char fu[] = {0x3075};
    static const fep_char ji[] = {0x3058};

    check("shi", shi, 1);
    check("si", shi, 1);
    check("chi", chi, 1);
    check("ti", chi, 1);
    check("tsu", tsu, 1);
    check("tu", tsu, 1);
    check("fu", fu, 1);
    check("hu", fu, 1);
    check("ji", ji, 1);
    check("zi", ji, 1);
}

static void test_youon(void)
{
    static const fep_char kya[] = {0x304D, 0x3083};
    static const fep_char sha[] = {0x3057, 0x3083};
    static const fep_char cha[] = {0x3061, 0x3083};
    static const fep_char nya[] = {0x306B, 0x3083};
    static const fep_char ja[] = {0x3058, 0x3083};

    check("kya", kya, 2);
    check("sha", sha, 2);
    check("sya", sha, 2);
    check("cha", cha, 2);
    check("tya", cha, 2);
    check("nya", nya, 2);
    check("ja", ja, 2);
    check("zya", ja, 2);
}

static void test_sokuon(void)
{
    static const fep_char kka[] = {0x3063, 0x304B};
    static const fep_char gakkou[] = {0x304C, 0x3063, 0x3053, 0x3046};
    static const fep_char issho[] = {0x3044, 0x3063, 0x3057, 0x3087};
    static const fep_char maccha[] = {0x307E, 0x3063, 0x3061, 0x3083};

    check("kka", kka, 2);
    check("gakkou", gakkou, 4);
    check("issho", issho, 4);
    check("maccha", maccha, 4);
}

static void test_n(void)
{
    static const fep_char n[] = {0x3093};
    static const fep_char nna[] = {0x3093, 0x306A};
    static const fep_char nka[] = {0x3093, 0x304B};
    static const fep_char na[] = {0x306A};
    static const fep_char nya[] = {0x306B, 0x3083};
    static const fep_char konnichiwa[] = {0x3053, 0x3093, 0x306B, 0x3061,
                                          0x308F};

    check("n", n, 1);
    check("nn", n, 1);
    check("nna", nna, 2);
    check("nka", nka, 2);
    check("na", na, 1);
    check("nya", nya, 2);
    check("konnichiwa", konnichiwa, 5);
}

static void test_unknown_and_pending(void)
{
    static const fep_char q[] = {'q'};
    static const fep_char kq[] = {'k', 'q'};
    static const fep_char a_space[] = {0x3042, ' '};
    romaji_state st;
    fep_char out[8];

    check("q", q, 1);
    check("kq", kq, 2);
    check("a ", a_space, 2);

    romaji_init(&st);
    TEST_ASSERT(strcmp(romaji_pending(&st), "") == 0);
    romaji_feed(&st, 'k', out, sizeof out / sizeof out[0]);
    TEST_ASSERT(strcmp(romaji_pending(&st), "k") == 0);
    romaji_feed(&st, 'y', out, sizeof out / sizeof out[0]);
    TEST_ASSERT(strcmp(romaji_pending(&st), "ky") == 0);
    romaji_feed(&st, 'a', out, sizeof out / sizeof out[0]);
    TEST_ASSERT(strcmp(romaji_pending(&st), "") == 0);
}

static void test_capacity(void)
{
    romaji_state st;
    fep_char out[1];

    romaji_init(&st);
    TEST_ASSERT_EQ_SIZE(0, romaji_feed(&st, 'k', out, 0));
    TEST_ASSERT_EQ_SIZE(0, romaji_feed(&st, 'a', out, 0));
    TEST_ASSERT(strcmp(romaji_pending(&st), "") == 0);
    TEST_ASSERT_EQ_SIZE(0, romaji_flush(&st, out, 0));
}

void test_romaji(void)
{
    test_basic();
    test_variants();
    test_youon();
    test_sokuon();
    test_n();
    test_unknown_and_pending();
    test_capacity();
}
