#ifndef FEP_TEST_H
#define FEP_TEST_H

#include <stddef.h>
#include <stdio.h>

extern int test_failures;

#define TEST_ASSERT(cond)                                                    \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            test_failures++;                                                 \
        }                                                                    \
    } while (0)

#define TEST_ASSERT_EQ_SIZE(expected, actual)                                \
    do {                                                                     \
        size_t expected_ = (size_t)(expected);                               \
        size_t actual_ = (size_t)(actual);                                   \
        if (expected_ != actual_) {                                          \
            fprintf(stderr, "FAIL %s:%d: expected %zu, got %zu\n",           \
                    __FILE__, __LINE__, expected_, actual_);                 \
            test_failures++;                                                 \
        }                                                                    \
    } while (0)

void test_text(void);
void test_romaji(void);
void test_convert(void);
void test_fep(void);
void test_sentences(void);
void test_session(void);

#endif /* FEP_TEST_H */
