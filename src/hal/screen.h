#ifndef FEP_HAL_SCREEN_H
#define FEP_HAL_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "hal/term.h"

/* Thin ncurses wrapper. Coordinates are 1-based rows/columns.
 * The core never sees curses; only this adapter does. */

bool screen_init(void);
void screen_restore(void);

void screen_size(int *rows, int *cols);
void screen_clear(void);
void screen_erase_eol(int row, int col);

/* UTF-8 text; returns the column after it, clamped to `cols`. */
int screen_puts(int row, int col, int cols, const char *text);
int screen_puts_attr(int row, int col, int cols, const char *text,
                     bool reverse);
int screen_width(const char *text);

void screen_flush(void);

/* Reads one key through ncurses (wide input). Returns 1 on a key, 0 on EOF. */
int screen_read_key(term_key *key);

#endif /* FEP_HAL_SCREEN_H */
