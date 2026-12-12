#include "test.h"

int test_failures = 0;

int main(void)
{
    test_text();
    test_romaji();
    test_convert();
    test_fep();
    test_sentences();
    test_session();

    if (test_failures != 0) {
        fprintf(stderr, "%d assertion(s) failed\n", test_failures);
        return 1;
    }
    puts("all tests passed");
    return 0;
}
