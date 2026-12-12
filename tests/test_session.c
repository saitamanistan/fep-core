#include "test.h"

#include <stdio.h>
#include <string.h>

#include "core/fep.h"
#include "core/utf8.h"
#include "hal/demo_dict.h"
#include "hal/session.h"

static void replay_file(const char *path)
{
    FILE *session = fopen(path, "r");
    fep_dict dict = {demo_dict_contains, demo_dict_candidate_at, NULL};
    fep engine;
    char expected[512];
    fep_key key;
    int index = 0;

    if (session == NULL) {
        fprintf(stderr, "FAIL session: cannot open %s\n", path);
        test_failures++;
        return;
    }

    fep_init(&engine, &dict);
    while (session_next(session, &key, expected, sizeof expected)) {
        fep_result result;
        char actual[512];
        size_t n = 0;
        size_t i;

        fep_handle_key(&engine, key, &result);
        index++;
        for (i = 0; i < result.committed_len; i++) {
            size_t written = fep_utf8_encode(result.committed[i],
                                             (uint8_t *)actual + n,
                                             sizeof actual - n);
            if (written == 0) {
                break;
            }
            n += written;
        }
        actual[n] = '\0';

        if (strcmp(actual, expected) != 0) {
            fprintf(stderr, "FAIL session %s key %d: expected \"%s\", got \"%s\"\n",
                    path, index, expected, actual);
            test_failures++;
        }
    }
    fclose(session);
}

void test_session(void)
{
    replay_file("tests/data/session_basic.txt");
    replay_file("tests/data/session_shrink.txt");
}
