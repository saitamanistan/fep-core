#ifndef FEP_HAL_TERM_H
#define FEP_HAL_TERM_H

#include <stdbool.h>
#include <stddef.h>

#include "core/fep_types.h"

typedef enum {
    TERM_KEY_NONE = 0,
    TERM_KEY_CHAR,
    TERM_KEY_SPACE,
    TERM_KEY_ENTER,
    TERM_KEY_ESC,
    TERM_KEY_BACKSPACE,
    TERM_KEY_DELETE,
    TERM_KEY_LEFT,
    TERM_KEY_RIGHT,
    TERM_KEY_UP,
    TERM_KEY_DOWN,
    TERM_KEY_HOME,
    TERM_KEY_END,
    TERM_KEY_TOGGLE,
    TERM_KEY_ASCII,
    TERM_KEY_QUIT
} term_key_type;

typedef struct {
    term_key_type type;
    char ch;
} term_key;

/* Thin POSIX terminal wrapper. Raw mode is enabled only for a TTY. */
bool term_init(void);
void term_restore(void);

/* Returns 1 when a key was read, 0 on EOF. */
int term_read_key(term_key *key);

void term_clear_line(void);
void term_write(const char *text);
void term_write_utf8(const fep_char *text, size_t len);
void term_flush(void);
void term_size(int *rows, int *cols);

/* Draw a status line pinned to the bottom row without moving the text cursor
 * that output written between begin/end lands on the normal screen. */
void term_status_begin(void);
void term_status_end(void);
void term_status_clear(void);

#endif /* FEP_HAL_TERM_H */
