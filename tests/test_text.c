#include "test.h"

#include "core/fep_types.h"
#include "core/utf8.h"

static void test_decode(void)
{
    static const uint8_t ascii[] = {'A'};
    static const uint8_t hira_a[] = {0xE3, 0x81, 0x82};          /* あ */
    static const uint8_t emoji[] = {0xF0, 0x9F, 0x98, 0x80};     /* 😀 */
    static const uint8_t truncated[] = {0xE3, 0x81};             /* あ cut short */
    static const uint8_t invalid[] = {0xFF};
    fep_char c = 0;

    TEST_ASSERT_EQ_SIZE(1, fep_utf8_decode(ascii, sizeof ascii, &c));
    TEST_ASSERT(c == 0x41);

    TEST_ASSERT_EQ_SIZE(3, fep_utf8_decode(hira_a, sizeof hira_a, &c));
    TEST_ASSERT(c == 0x3042);

    TEST_ASSERT_EQ_SIZE(4, fep_utf8_decode(emoji, sizeof emoji, &c));
    TEST_ASSERT(c == 0x1F600);

    TEST_ASSERT_EQ_SIZE(2, fep_utf8_decode(truncated, sizeof truncated, &c));
    TEST_ASSERT(c == FEP_CHAR_REPLACEMENT);

    TEST_ASSERT_EQ_SIZE(1, fep_utf8_decode(invalid, sizeof invalid, &c));
    TEST_ASSERT(c == FEP_CHAR_REPLACEMENT);

    TEST_ASSERT_EQ_SIZE(0, fep_utf8_decode(truncated, 0, &c));
    TEST_ASSERT(c == FEP_CHAR_REPLACEMENT);
}

static void test_encode(void)
{
    uint8_t buf[8];
    static const uint8_t hira_a[] = {0xE3, 0x81, 0x82};
    static const uint8_t emoji[] = {0xF0, 0x9F, 0x98, 0x80};

    TEST_ASSERT_EQ_SIZE(1, fep_utf8_encode('A', buf, sizeof buf));
    TEST_ASSERT(buf[0] == 'A');

    TEST_ASSERT_EQ_SIZE(3, fep_utf8_encode(0x3042, buf, sizeof buf));
    TEST_ASSERT(buf[0] == hira_a[0]);
    TEST_ASSERT(buf[1] == hira_a[1]);
    TEST_ASSERT(buf[2] == hira_a[2]);

    TEST_ASSERT_EQ_SIZE(4, fep_utf8_encode(0x1F600, buf, sizeof buf));
    TEST_ASSERT(buf[0] == emoji[0]);
    TEST_ASSERT(buf[1] == emoji[1]);
    TEST_ASSERT(buf[2] == emoji[2]);
    TEST_ASSERT(buf[3] == emoji[3]);

    TEST_ASSERT_EQ_SIZE(0, fep_utf8_encode(0x3042, buf, 2));
}

static void test_count(void)
{
    /* あ A 😀 */
    static const uint8_t text[] = {0xE3, 0x81, 0x82, 'A',
                                   0xF0, 0x9F, 0x98, 0x80};

    TEST_ASSERT_EQ_SIZE(3, fep_utf8_count(text, sizeof text));
    TEST_ASSERT_EQ_SIZE(0, fep_utf8_count(text, 0));
    TEST_ASSERT_EQ_SIZE(1, fep_utf8_count(text, 2)); /* truncated -> 1 */
}

static void test_next_prev(void)
{
    /* あ A 😀 */
    static const uint8_t text[] = {0xE3, 0x81, 0x82, 'A',
                                   0xF0, 0x9F, 0x98, 0x80};
    const uint8_t *begin = text;
    const uint8_t *end = text + sizeof text;
    const uint8_t *p = begin;

    p = fep_utf8_next(p, end);
    TEST_ASSERT(p == begin + 3);
    p = fep_utf8_next(p, end);
    TEST_ASSERT(p == begin + 4);
    p = fep_utf8_next(p, end);
    TEST_ASSERT(p == end);
    TEST_ASSERT(fep_utf8_next(p, end) == end);

    TEST_ASSERT(fep_utf8_prev(begin, end) == begin + 4);
    TEST_ASSERT(fep_utf8_prev(begin, begin + 4) == begin + 3);
    TEST_ASSERT(fep_utf8_prev(begin, begin + 3) == begin);
    TEST_ASSERT(fep_utf8_prev(begin, begin) == begin);
}

static void test_to_chars(void)
{
    /* あ A 😀 */
    static const uint8_t text[] = {0xE3, 0x81, 0x82, 'A',
                                   0xF0, 0x9F, 0x98, 0x80};
    fep_char chars[8];

    TEST_ASSERT_EQ_SIZE(3, fep_utf8_to_chars(text, sizeof text, chars, 8));
    TEST_ASSERT(chars[0] == 0x3042);
    TEST_ASSERT(chars[1] == 'A');
    TEST_ASSERT(chars[2] == 0x1F600);

    TEST_ASSERT_EQ_SIZE(1, fep_utf8_to_chars(text, sizeof text, chars, 1));
    TEST_ASSERT(chars[0] == 0x3042);
}

void test_text(void)
{
    test_decode();
    test_encode();
    test_count();
    test_next_prev();
    test_to_chars();
}
