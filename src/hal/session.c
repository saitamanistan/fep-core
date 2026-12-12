#include "hal/session.h"

#include <string.h>

#include "core/utf8.h"

#define LINE_MAX_BYTES 4096

static const struct {
    const char *name;
    fep_key_type type;
} KEY_NAMES[] = {
    {"SPACE", FEP_KEY_SPACE},   {"ENTER", FEP_KEY_ENTER},
    {"ESC", FEP_KEY_ESC},       {"BS", FEP_KEY_BACKSPACE},
    {"LEFT", FEP_KEY_LEFT},     {"RIGHT", FEP_KEY_RIGHT},
    {"TOGGLE", FEP_KEY_TOGGLE},
};

static const char *key_name(fep_key key)
{
    size_t i;

    if (key.type == FEP_KEY_CHAR) {
        static char letter[2];
        letter[0] = key.ch;
        letter[1] = '\0';
        return letter;
    }
    for (i = 0; i < sizeof KEY_NAMES / sizeof KEY_NAMES[0]; i++) {
        if (KEY_NAMES[i].type == key.type) {
            return KEY_NAMES[i].name;
        }
    }
    return "?";
}

static bool parse_key_name(const char *name, fep_key *key)
{
    size_t i;

    key->ch = 0;
    if (name[0] != '\0' && name[1] == '\0' && name[0] >= 'a' &&
        name[0] <= 'z') {
        key->type = FEP_KEY_CHAR;
        key->ch = name[0];
        return true;
    }
    for (i = 0; i < sizeof KEY_NAMES / sizeof KEY_NAMES[0]; i++) {
        if (strcmp(KEY_NAMES[i].name, name) == 0) {
            key->type = KEY_NAMES[i].type;
            return true;
        }
    }
    return false;
}

int session_next(FILE *file, fep_key *key, char *expected, size_t cap)
{
    char line[LINE_MAX_BYTES];

    expected[0] = '\0';
    while (fgets(line, sizeof line, file) != NULL) {
        char *sep;
        size_t len = strlen(line);

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0 || line[0] == '#') {
            continue;
        }

        sep = strstr(line, " => ");
        if (sep != NULL) {
            size_t text_len;

            *sep = '\0';
            text_len = strlen(sep + 4);
            if (text_len >= cap) {
                text_len = cap - 1;
            }
            memcpy(expected, sep + 4, text_len);
            expected[text_len] = '\0';
        }
        if (parse_key_name(line, key)) {
            return 1;
        }
    }
    return 0;
}

void session_write(FILE *file, fep_key key, const fep_result *result)
{
    size_t i;

    fprintf(file, "%s", key_name(key));
    if (result->committed_len > 0) {
        fprintf(file, " => ");
        for (i = 0; i < result->committed_len; i++) {
            uint8_t buffer[4];
            size_t n = fep_utf8_encode(result->committed[i], buffer,
                                       sizeof buffer);
            if (n > 0) {
                fwrite(buffer, 1, n, file);
            }
        }
    }
    fprintf(file, "\n");
}
