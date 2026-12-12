#define _XOPEN_SOURCE 700
#define _XOPEN_SOURCE_EXTENDED 1
#define _DEFAULT_SOURCE 1

#include "hal/screen.h"

#include <locale.h>
#include <ncurses.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "core/utf8.h"

static bool active;

bool screen_init(void)
{
    setlocale(LC_ALL, "");
    if (initscr() == NULL) {
        return false;
    }
    cbreak();
    noecho();
    nonl();
    intrflush(stdscr, FALSE);
    keypad(stdscr, TRUE);
    curs_set(0);
    set_escdelay(25);
    active = true;
    return true;
}

void screen_restore(void)
{
    if (active) {
        endwin();
        active = false;
    }
}

void screen_size(int *rows, int *cols)
{
    getmaxyx(stdscr, *rows, *cols);
    if (*rows <= 0) {
        *rows = 24;
    }
    if (*cols <= 0) {
        *cols = 80;
    }
}

void screen_clear(void)
{
    erase();
}

void screen_erase_eol(int row, int col)
{
    if (row < 1) {
        row = 1;
    }
    if (col < 1) {
        col = 1;
    }
    move(row - 1, col - 1);
    clrtoeol();
}

static size_t to_wide(const char *text, wchar_t *out, size_t cap)
{
    const uint8_t *p = (const uint8_t *)text;
    size_t remaining = strlen(text);
    size_t count = 0;

    while (remaining > 0 && count + 1 < cap) {
        fep_char c;
        size_t n = fep_utf8_decode(p, remaining, &c);

        if (n == 0) {
            break;
        }
        out[count++] = (wchar_t)c;
        p += n;
        remaining -= n;
    }
    out[count] = L'\0';
    return count;
}

int screen_width(const char *text)
{
    wchar_t wide[1024];
    size_t count = to_wide(text, wide, sizeof wide / sizeof wide[0]);
    int width = 0;
    size_t i;

    for (i = 0; i < count; i++) {
        int w = wcwidth(wide[i]);
        width += w > 0 ? w : 0;
    }
    return width;
}

int screen_puts(int row, int col, int cols, const char *text)
{
    return screen_puts_attr(row, col, cols, text, false);
}

int screen_puts_attr(int row, int col, int cols, const char *text,
                     bool reverse)
{
    wchar_t wide[1024];
    size_t count = to_wide(text, wide, sizeof wide / sizeof wide[0]);
    int cursor = col;
    size_t i;

    if (row < 1 || col < 1 || col > cols) {
        return col;
    }
    move(row - 1, col - 1);
    if (reverse) {
        attron(A_REVERSE);
    }
    for (i = 0; i < count; i++) {
        int w = wcwidth(wide[i]);

        if (w < 0) {
            w = 0;
        }
        if (cursor + w - 1 > cols) {
            break;
        }
        addnwstr(&wide[i], 1);
        cursor += w;
    }
    if (reverse) {
        attroff(A_REVERSE);
    }
    return cursor;
}

void screen_flush(void)
{
    refresh();
}

int screen_read_key(term_key *key)
{
    wint_t wch;
    int rc;

    key->ch = 0;
    rc = get_wch(&wch);
    if (rc == ERR) {
        return 0;
    }

    if (rc == KEY_CODE_YES) {
        switch (wch) {
        case KEY_LEFT:
            key->type = TERM_KEY_LEFT;
            return 1;
        case KEY_RIGHT:
            key->type = TERM_KEY_RIGHT;
            return 1;
        case KEY_UP:
            key->type = TERM_KEY_UP;
            return 1;
        case KEY_DOWN:
            key->type = TERM_KEY_DOWN;
            return 1;
        case KEY_HOME:
            key->type = TERM_KEY_HOME;
            return 1;
        case KEY_END:
            key->type = TERM_KEY_END;
            return 1;
        case KEY_DC:
            key->type = TERM_KEY_DELETE;
            return 1;
        case KEY_BACKSPACE:
            key->type = TERM_KEY_BACKSPACE;
            return 1;
        default:
            key->type = TERM_KEY_NONE;
            return 1;
        }
    }

    if (wch > 0x20 && wch < 0x7F) {
        key->type = TERM_KEY_CHAR;
        key->ch = (char)wch;
        return 1;
    }
    switch (wch) {
    case ' ':
        key->type = TERM_KEY_SPACE;
        break;
    case '\n':
    case '\r':
    case KEY_ENTER:
        key->type = TERM_KEY_ENTER;
        break;
    case 0x1B:
        key->type = TERM_KEY_ESC;
        break;
    case 0x7F:
    case 0x08:
        key->type = TERM_KEY_BACKSPACE;
        break;
    case 0x03:
    case 0x04:
        key->type = TERM_KEY_QUIT;
        break;
    case 0x00:
    case 0x14:
        key->type = TERM_KEY_TOGGLE;
        break;
    case 0x05:
        key->type = TERM_KEY_ASCII;
        break;
    default:
        key->type = TERM_KEY_NONE;
        break;
    }
    return 1;
}
