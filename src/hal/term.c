#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE

#include "hal/term.h"

#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#include "core/utf8.h"

static bool is_tty;
static bool raw_mode;
static struct termios original;

static int read_byte(unsigned char *c)
{
    return read(STDIN_FILENO, c, 1) == 1;
}

bool term_init(void)
{
    struct termios raw;

    is_tty = isatty(STDIN_FILENO) && isatty(STDOUT_FILENO);
    if (!is_tty) {
        return false;
    }
    if (tcgetattr(STDIN_FILENO, &original) != 0) {
        return false;
    }

    raw = original;
    raw.c_lflag &= ~(ICANON | ECHO | ISIG);
    raw.c_iflag &= ~(IXON | ICRNL);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
        return false;
    }
    raw_mode = true;
    return true;
}

void term_restore(void)
{
    if (raw_mode) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &original);
        raw_mode = false;
    }
}

static int read_escape(term_key *key)
{
    unsigned char seq[4];
    size_t n = 1;

    seq[0] = 0x1B;
    for (;;) {
        fd_set set;
        struct timeval timeout = {0, 10000};
        int ready;

        FD_ZERO(&set);
        FD_SET(STDIN_FILENO, &set);
        ready = select(STDIN_FILENO + 1, &set, NULL, NULL, &timeout);
        if (ready <= 0) {
            break;
        }
        if (!read_byte(&seq[n])) {
            break;
        }
        n++;
        if (n >= sizeof seq) {
            break;
        }
        if (n == 2 && seq[1] != '[' && seq[1] != 'O') {
            break;
        }
        if (n == 3) {
            if (seq[1] == 'O') {
                break;
            }
            if (seq[2] >= '@' && seq[2] <= '~' && seq[2] != '[') {
                break;
            }
        }
        if (n == 4) {
            break;
        }
    }

    if (n == 1) {
        key->type = TERM_KEY_ESC;
        return 1;
    }
    if (n >= 3 && (seq[1] == '[' || seq[1] == 'O')) {
        switch (seq[2]) {
        case 'A':
            key->type = TERM_KEY_UP;
            return 1;
        case 'B':
            key->type = TERM_KEY_DOWN;
            return 1;
        case 'C':
            key->type = TERM_KEY_RIGHT;
            return 1;
        case 'D':
            key->type = TERM_KEY_LEFT;
            return 1;
        case 'H':
            key->type = TERM_KEY_HOME;
            return 1;
        case 'F':
            key->type = TERM_KEY_END;
            return 1;
        case '3':
            if (n >= 4 && seq[3] == '~') {
                key->type = TERM_KEY_DELETE;
                return 1;
            }
            break;
        default:
            break;
        }
    }

    key->type = TERM_KEY_NONE;
    return 1;
}

int term_read_key(term_key *key)
{
    unsigned char c;

    key->ch = 0;
    if (!read_byte(&c)) {
        return 0;
    }
    if (c == 0x1B) {
        return read_escape(key);
    }

    if (c > 0x20 && c < 0x7F) {
        key->type = TERM_KEY_CHAR;
        key->ch = (char)c;
        return 1;
    }

    switch (c) {
    case ' ':
        key->type = TERM_KEY_SPACE;
        break;
    case '\r':
    case '\n':
        key->type = TERM_KEY_ENTER;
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

void term_clear_line(void)
{
    if (is_tty) {
        printf("\r\033[K");
    }
}

void term_write(const char *text)
{
    fputs(text, stdout);
}

void term_write_utf8(const fep_char *text, size_t len)
{
    size_t i;

    for (i = 0; i < len; i++) {
        uint8_t buffer[4];
        size_t n = fep_utf8_encode(text[i], buffer, sizeof buffer);

        if (n > 0) {
            fwrite(buffer, 1, n, stdout);
        }
    }
}

void term_flush(void)
{
    fflush(stdout);
}

void term_size(int *rows, int *cols)
{
    struct winsize ws;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_row > 0 &&
        ws.ws_col > 0) {
        *rows = ws.ws_row;
        *cols = ws.ws_col;
    } else {
        *rows = 24;
        *cols = 80;
    }
}

void term_status_begin(void)
{
    int rows;
    int cols;

    if (!is_tty) {
        return;
    }
    term_size(&rows, &cols);
    printf("\033[s");          /* save cursor */
    printf("\033[%d;1H", rows); /* bottom row */
    printf("\033[K");
}

void term_status_end(void)
{
    if (!is_tty) {
        return;
    }
    printf("\033[u"); /* restore cursor */
    fflush(stdout);
}

void term_status_clear(void)
{
    int rows;
    int cols;

    if (!is_tty) {
        return;
    }
    term_size(&rows, &cols);
    printf("\033[s");
    printf("\033[%d;1H\033[K", rows);
    printf("\033[u");
    fflush(stdout);
}
