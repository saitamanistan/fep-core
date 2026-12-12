#ifndef FEP_FEP_H
#define FEP_FEP_H

#include <stdbool.h>
#include <stddef.h>

#include "core/dict.h"
#include "core/fep_types.h"
#include "core/romaji.h"

typedef enum {
    FEP_OFF = 0,
    FEP_IDLE,
    FEP_INPUT,
    FEP_CONVERT,
    FEP_CANDIDATE
} fep_state;

typedef enum {
    FEP_KEY_CHAR,
    FEP_KEY_SPACE,
    FEP_KEY_ENTER,
    FEP_KEY_ESC,
    FEP_KEY_BACKSPACE,
    FEP_KEY_TOGGLE,
    FEP_KEY_LEFT,
    FEP_KEY_RIGHT,
    FEP_KEY_ASCII_TOGGLE
} fep_key_type;

typedef struct {
    fep_key_type type;
    char ch; /* used by FEP_KEY_CHAR */
} fep_key;

#define FEP_CANDIDATE_MAX_CHARS 32
#define FEP_CANDIDATE_LIST_MAX 24
#define FEP_ROMAJI_TEXT_MAX 8

typedef struct {
    fep_char committed[FEP_INPUT_MAX_CHARS];
    size_t committed_len;
} fep_result;

typedef struct {
    const fep_dict *dict;
    fep_state state;
    fep_char input[FEP_INPUT_MAX_CHARS];
    size_t input_len;
    /* Keystrokes that produced each input character (for 英字 candidates). */
    char romaji_text[FEP_INPUT_MAX_CHARS][FEP_ROMAJI_TEXT_MAX];
    uint8_t romaji_text_len[FEP_INPUT_MAX_CHARS];
    char pending_text[FEP_ROMAJI_TEXT_MAX];
    uint8_t pending_text_len;
    char pending_upper; /* unused */
    bool ascii_run;
    bool span_ascii;
    fep_char ascii_key[FEP_INPUT_MAX_CHARS];
    size_t ascii_key_len;
    romaji_state romaji;
    size_t convert_len;
    size_t lookahead_len;
    size_t span_first;
    size_t span_second;
    bool prefer_okurigana;
    bool kana_first;
    bool ascii_mode;
    bool has_candidate;
    fep_char candidate[FEP_CANDIDATE_MAX_CHARS];
    size_t candidate_len;
    /* candidate cycling */
    fep_char candidates[FEP_CANDIDATE_LIST_MAX][FEP_CANDIDATE_MAX_CHARS];
    size_t candidate_lengths[FEP_CANDIDATE_LIST_MAX];
    size_t candidate_count;
    size_t candidate_index;
} fep;

void fep_init(fep *f, const fep_dict *dict);
void fep_handle_key(fep *f, fep_key key, fep_result *out);

/* Read-only snapshot for the front end (FEPIN). The pointers alias the engine
 * state and stay valid until the next fep_handle_key call. */
typedef struct {
    fep_state state;
    bool ascii_mode;
    const fep_char *input;
    size_t input_len;
    size_t convert_len;
    size_t lookahead_len;
    size_t span_first;
    size_t span_second;
    bool prefer_okurigana;
    const fep_char *candidate;
    size_t candidate_len;
    const fep_char (*candidates)[FEP_CANDIDATE_MAX_CHARS];
    const size_t *candidate_lengths;
    size_t candidate_count;
    size_t candidate_index;
    const char *romaji_pending;
} fep_view;

void fep_view_get(const fep *f, fep_view *view);

#endif /* FEP_FEP_H */
