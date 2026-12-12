#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/convert.h"
#include "core/fep.h"
#include "core/utf8.h"

#include "hal/demo_dict.h"
#include "hal/screen.h"
#include "hal/session.h"
#include "hal/skk_dict.h"
#include "hal/term.h"

#define DOCUMENT_CAP 8192

static bool plain_mode;
static bool debug_mode;

static char document[DOCUMENT_CAP];
static size_t document_len;

static const char *mode_label(fep_state state)
{
    switch (state) {
    case FEP_OFF:
        return "OFF";
    case FEP_IDLE:
        return "あ";
    case FEP_INPUT:
        return "あ";
    case FEP_CONVERT:
        return "変";
    case FEP_CANDIDATE:
        return "候補";
    default:
        return "?";
    }
}

static const char *state_name(fep_state state)
{
    switch (state) {
    case FEP_OFF:
        return "OFF";
    case FEP_IDLE:
        return "IDLE";
    case FEP_INPUT:
        return "INPUT";
    case FEP_CONVERT:
        return "CONVERT";
    case FEP_CANDIDATE:
        return "CANDIDATE";
    default:
        return "?";
    }
}

/* ---- small UTF-8 string builder ---------------------------------------- */

static void sb_add(char *buf, size_t cap, size_t *len, const char *text)
{
    size_t n = strlen(text);

    if (*len + n >= cap) {
        n = cap - *len - 1;
    }
    memcpy(buf + *len, text, n);
    *len += n;
    buf[*len] = '\0';
}

static void sb_add_chars(char *buf, size_t cap, size_t *len,
                         const fep_char *text, size_t count)
{
    size_t i;

    for (i = 0; i < count; i++) {
        uint8_t tmp[4];
        size_t n = fep_utf8_encode(text[i], tmp, sizeof tmp);

        if (n == 0 || *len + n >= cap) {
            break;
        }
        memcpy(buf + *len, tmp, n);
        *len += n;
    }
    buf[*len] = '\0';
}

static void sb_add_size(char *buf, size_t cap, size_t *len, size_t value)
{
    char tmp[32];

    snprintf(tmp, sizeof tmp, "%zu", value);
    sb_add(buf, cap, len, tmp);
}

/* ---- document buffer ---------------------------------------------------- */

static void document_append(const fep_result *result)
{
    size_t i;

    for (i = 0; i < result->committed_len; i++) {
        uint8_t tmp[4];
        size_t n = fep_utf8_encode(result->committed[i], tmp, sizeof tmp);

        if (n == 0) {
            continue;
        }
        if (document_len + n + 1 >= sizeof document) {
            size_t drop = document_len / 2;
            memmove(document, document + drop, document_len - drop);
            document_len -= drop;
        }
        memcpy(document + document_len, tmp, n);
        document_len += n;
    }
    document[document_len] = '\0';
}

static void document_newline(void)
{
    if (document_len + 1 < sizeof document) {
        document[document_len++] = '\n';
        document[document_len] = '\0';
    }
}

static void write_chars(FILE *out, const fep_char *text, size_t len)
{
    size_t i;

    for (i = 0; i < len; i++) {
        uint8_t tmp[4];
        size_t n = fep_utf8_encode(text[i], tmp, sizeof tmp);

        if (n > 0) {
            fwrite(tmp, 1, n, out);
        }
    }
}

/* ---- plain (line-oriented) rendering ----------------------------------- */

static void render_plain(const fep_view *v)
{
    FILE *out = stderr;

    fprintf(out, "[%s] ", v->ascii_mode ? "\u82f1" : mode_label(v->state));
    if (v->state == FEP_CONVERT) {
        fprintf(out, "[");
        write_chars(out, v->input, v->convert_len);
        if (v->candidate_len > 0) {
            fprintf(out, "\u2192");
            write_chars(out, v->candidate, v->candidate_len);
        }
        fprintf(out, "] ");
        write_chars(out, v->input + v->convert_len,
                    v->input_len - v->convert_len);
        if (v->candidate_count > 1) {
            fprintf(out, " (%zu/%zu)", v->candidate_index + 1,
                    v->candidate_count);
        }
        fprintf(out, " | Sp:next Enter:commit <- ->:resize Esc:cancel");
    } else if (v->state == FEP_OFF) {
        fprintf(out, "| ^T:ON");
    } else {
        write_chars(out, v->input, v->input_len);
        fprintf(out, "%s", v->romaji_pending);
        fprintf(out, " | Sp:convert Enter:commit Esc:cancel BS:del ^T:ON/OFF");
    }
    fprintf(out, "\n");
}

static void print_debug_plain(const fep_view *v, const fep_dict *dict)
{
    fep_bunsetsu_span span = {0, 0, false};

    if (v->input_len > 0) {
        span = fep_bunsetsu_lookahead(dict, v->input, v->input_len);
    }
    fprintf(stderr,
            "[dbg] state=%s input=%zu match=%zu+%zu span=%zu+%zu okuri=%d "
            "cand=%zu/%zu\n",
            state_name(v->state), v->input_len, span.first_len,
            span.lookahead_len, v->span_first, v->span_second,
            (int)v->prefer_okurigana,
            v->candidate_count == 0 ? 0 : v->candidate_index + 1,
            v->candidate_count);
}

/* ---- screen rendering --------------------------------------------------- */

#define MAX_DOC_LINES 512

static void draw_document(int area_rows, int cols)
{
    const char *starts[MAX_DOC_LINES];
    int count = 0;
    int first;
    int row = 1;
    const char *p = document;
    int i;

    starts[count++] = document;
    while (*p != '\0' && count < MAX_DOC_LINES) {
        if (*p == '\n') {
            starts[count++] = p + 1;
        }
        p++;
    }

    first = count > area_rows ? count - area_rows : 0;
    for (i = first; i < count && row <= area_rows; i++) {
        const char *line = starts[i];
        size_t len = 0;
        char tmp[DOCUMENT_CAP];

        while (line[len] != '\0' && line[len] != '\n') {
            len++;
        }
        if (len >= sizeof tmp) {
            len = sizeof tmp - 1;
        }
        memcpy(tmp, line, len);
        tmp[len] = '\0';

        /* Long line: keep the tail so recent text stays visible. */
        while (screen_width(tmp) > cols - 2 && tmp[0] != '\0') {
            size_t cut = 1;
            while (tmp[cut] != '\0' && (tmp[cut] & 0xC0) == 0x80) {
                cut++;
            }
            memmove(tmp, tmp + cut, strlen(tmp + cut) + 1);
        }
        screen_puts(row++, 1, cols, tmp);
    }
}

static void draw_status_bar(const fep_view *v, int row, int cols)
{
    char buf[1024];
    size_t len = 0;

    buf[0] = '\0';
    sb_add(buf, sizeof buf, &len, "[");
    sb_add(buf, sizeof buf, &len,
           v->ascii_mode ? "\u82f1" : mode_label(v->state));
    sb_add(buf, sizeof buf, &len, "] ");

    if (v->state == FEP_CONVERT) {
        sb_add(buf, sizeof buf, &len, "[");
        sb_add_chars(buf, sizeof buf, &len, v->input, v->convert_len);
        if (v->candidate_len > 0) {
            sb_add(buf, sizeof buf, &len, "\u2192");
            sb_add_chars(buf, sizeof buf, &len, v->candidate, v->candidate_len);
        }
        sb_add(buf, sizeof buf, &len, "] ");
        sb_add_chars(buf, sizeof buf, &len, v->input + v->convert_len,
                     v->input_len - v->convert_len);
        sb_add(buf, sizeof buf, &len,
               " | Sp:next Enter:commit <- ->:resize Esc:cancel");
    } else if (v->state == FEP_OFF) {
        sb_add(buf, sizeof buf, &len, "| ^T:ON");
    } else {
        sb_add_chars(buf, sizeof buf, &len, v->input, v->input_len);
        sb_add(buf, sizeof buf, &len, v->romaji_pending);
        sb_add(buf, sizeof buf, &len,
               " | Sp:convert Enter:commit Esc:cancel BS:del ^T:ON/OFF");
    }

    screen_erase_eol(row, 1);
    screen_puts(row, 1, cols, buf);
}

static void draw_state_line(const fep_view *v, const fep_dict *dict, int row,
                            int cols)
{
    char buf[1024];
    size_t len = 0;
    fep_bunsetsu_span predicted = {0, 0, false};

    if (v->state != FEP_CONVERT && v->input_len > 0) {
        predicted = fep_bunsetsu_lookahead(dict, v->input, v->input_len);
    }

    buf[0] = '\0';
    sb_add(buf, sizeof buf, &len, "state=");
    sb_add(buf, sizeof buf, &len, state_name(v->state));
    sb_add(buf, sizeof buf, &len, "  input=");
    sb_add_size(buf, sizeof buf, &len, v->input_len);
    if (v->state == FEP_CONVERT) {
        sb_add(buf, sizeof buf, &len, "  span=");
        sb_add_size(buf, sizeof buf, &len, v->span_first);
        sb_add(buf, sizeof buf, &len, "+");
        sb_add_size(buf, sizeof buf, &len, v->span_second);
        sb_add(buf, sizeof buf, &len, "  okuri=");
        sb_add(buf, sizeof buf, &len, v->prefer_okurigana ? "yes" : "no");
    } else if (predicted.matched) {
        sb_add(buf, sizeof buf, &len, "  next=");
        sb_add_size(buf, sizeof buf, &len, predicted.first_len);
        sb_add(buf, sizeof buf, &len, "+");
        sb_add_size(buf, sizeof buf, &len, predicted.lookahead_len);
    }
    if (v->candidate_count > 0) {
        sb_add(buf, sizeof buf, &len, "  cand=");
        sb_add_size(buf, sizeof buf, &len, v->candidate_index + 1);
        sb_add(buf, sizeof buf, &len, "/");
        sb_add_size(buf, sizeof buf, &len, v->candidate_count);
    }
    screen_erase_eol(row, 1);
    screen_puts(row, 1, cols, buf);
}

static void draw_buffer_line(const fep_view *v, int row, int cols)
{
    char buf[1024];
    size_t len = 0;

    buf[0] = '\0';
    sb_add(buf, sizeof buf, &len, "kana-buffer: ");
    sb_add_chars(buf, sizeof buf, &len, v->input, v->input_len);
    sb_add(buf, sizeof buf, &len, "   romaji: ");
    sb_add(buf, sizeof buf, &len, v->romaji_pending);
    screen_erase_eol(row, 1);
    screen_puts(row, 1, cols, buf);
}

static void draw_separator(int area_rows, int col)
{
    int r;

    for (r = 1; r <= area_rows; r++) {
        screen_puts(r, col, col, "|");
    }
}

static void draw_candidate_panel(const fep_view *v, int area_rows, int col,
                                 int cols)
{
    char buf[512];
    size_t len = 0;
    int row = 1;
    size_t i;

    buf[0] = '\0';
    sb_add(buf, sizeof buf, &len, "candidates");
    if (v->candidate_count > 0) {
        sb_add(buf, sizeof buf, &len, " (");
        sb_add_size(buf, sizeof buf, &len, v->candidate_index + 1);
        sb_add(buf, sizeof buf, &len, "/");
        sb_add_size(buf, sizeof buf, &len, v->candidate_count);
        sb_add(buf, sizeof buf, &len, ")");
    }
    screen_puts_attr(row++, col, cols, buf, true);

    if (v->candidate_count == 0) {
        screen_puts(row, col, cols,
                    v->state == FEP_CONVERT ? "(no candidates)"
                                            : "(press Space to convert)");
        return;
    }

    for (i = 0; i < v->candidate_count && row <= area_rows; i++) {
        len = 0;
        buf[0] = '\0';
        sb_add_size(buf, sizeof buf, &len, i + 1);
        sb_add(buf, sizeof buf, &len, ". ");
        sb_add_chars(buf, sizeof buf, &len, v->candidates[i],
                     v->candidate_lengths[i]);
        screen_puts_attr(row++, col, cols, buf, i == v->candidate_index);
    }
}

static void render_screen(const fep_view *v, const fep_dict *dict)
{
    int rows;
    int cols;
    int area_rows;
    int left_width;
    int panel_col;

    screen_size(&rows, &cols);
    if (rows < 6) {
        rows = 6;
    }
    if (cols < 30) {
        cols = 30;
    }

    area_rows = rows - 3;

    left_width = (cols * 2) / 3;
    if (left_width < 20) {
        left_width = 20;
    }
    panel_col = left_width + 2;
    if (cols - panel_col + 1 < 16) {
        panel_col = cols - 15;
    }
    if (panel_col < 1) {
        panel_col = 1;
    }

    screen_clear();
    draw_document(area_rows, left_width);
    if (panel_col > left_width + 1) {
        draw_separator(area_rows, left_width + 1);
    }
    draw_candidate_panel(v, area_rows, panel_col, cols);
    draw_status_bar(v, area_rows + 1, cols);
    draw_state_line(v, dict, area_rows + 2, cols);
    draw_buffer_line(v, area_rows + 3, cols);
    screen_flush();
}

int main(void)
{
    skk_dict real_dict;
    fep_dict dict;
    bool use_real = false;
    const char *dict_spec = getenv("FEP_DICT");
    const char *replay_path = getenv("FEP_REPLAY");
    const char *record_path = getenv("FEP_RECORD");
    FILE *record = NULL;
    fep f;

    if (dict_spec != NULL) {
        char data_path[512];
        char index_path[512];
        const char *colon = strrchr(dict_spec, ':');

        if (colon != NULL && (size_t)(colon - dict_spec) < sizeof data_path) {
            size_t n = (size_t)(colon - dict_spec);

            memcpy(data_path, dict_spec, n);
            data_path[n] = '\0';
            snprintf(index_path, sizeof index_path, "%s", colon + 1);
            if (skk_dict_open(&real_dict, data_path, index_path)) {
                skk_dict_bind(&real_dict, &dict);
                use_real = true;
            } else {
                fprintf(stderr, "error: cannot open FEP_DICT %s\n", dict_spec);
                return 1;
            }
        }
    }
    if (!use_real) {
        dict.contains = demo_dict_contains;
        dict.candidate_at = demo_dict_candidate_at;
        dict.ctx = NULL;
    }

    /* PoC: this demo plays the FEPIN role and calls the engine directly.
     * The target design puts FEPCORE behind a software-interrupt link;
     * see docs/ARCHITECTURE.md and core/fep_link.h. */
    plain_mode = getenv("FEP_DEMO_PLAIN") != NULL;
    debug_mode = getenv("FEP_DEMO_DEBUG") != NULL;

    fep_init(&f, &dict);
    fprintf(stderr, "FEP console demo (%s dictionary)\n",
            use_real ? "real SKK" : "demo-only in-memory");
    if (replay_path != NULL) {
        fprintf(stderr, "replay: %s\n", replay_path);
    } else if (record_path != NULL) {
        fprintf(stderr, "record: %s\n", record_path);
    } else {
        fprintf(stderr, "Ctrl-T: ON/OFF  Ctrl-C: quit\n");
    }
    if (use_real) {
        fprintf(stderr, "dict: %s\n", dict_spec);
    }

    if (record_path != NULL) {
        record = fopen(record_path, "w");
        if (record == NULL) {
            fprintf(stderr, "error: cannot write %s\n", record_path);
            return 1;
        }
        fprintf(record, "# FEP session\n");
    }

    if (replay_path != NULL) {
        FILE *session = fopen(replay_path, "r");
        char expected[512];
        fep_key key;
        int mismatches = 0;
        int index = 0;

        if (session == NULL) {
            fprintf(stderr, "error: cannot read %s\n", replay_path);
            if (record != NULL) {
                fclose(record);
            }
            return 1;
        }

        while (session_next(session, &key, expected, sizeof expected)) {
            fep_result result;
            char actual[512];
            size_t n = 0;
            size_t i;

            fep_handle_key(&f, key, &result);
            index++;
            if (record != NULL) {
                session_write(record, key, &result);
            }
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
                fprintf(stderr,
                        "replay: key %d: expected \"%s\", got \"%s\"\n", index,
                        expected, actual);
                mismatches++;
            }
        }
        fclose(session);
        if (record != NULL) {
            fclose(record);
        }
        if (use_real) {
            skk_dict_close(&real_dict);
        }
        printf("replay: %d keys, %d mismatch(es)\n", index, mismatches);
        return mismatches == 0 ? 0 : 1;
    }

    (void)term_init();
    if (!plain_mode) {
        if (!screen_init()) {
            fprintf(stderr, "error: cannot initialise ncurses\n");
            return 1;
        }
    }
    {
        fep_view view;

        fep_view_get(&f, &view);
        render_screen(&view, &dict);
        if (plain_mode) {
            render_plain(&view);
        }
    }

    for (;;) {
        term_key tkey;
        fep_key key;
        fep_result result;
        bool have_key = true;

        if (plain_mode) {
            if (!term_read_key(&tkey)) {
                break;
            }
        } else if (!screen_read_key(&tkey)) {
            break;
        }
        if (tkey.type == TERM_KEY_QUIT) {
            break;
        }

        key.ch = 0;
        switch (tkey.type) {
        case TERM_KEY_CHAR:
            key.type = FEP_KEY_CHAR;
            key.ch = tkey.ch;
            break;
        case TERM_KEY_SPACE:
            key.type = FEP_KEY_SPACE;
            break;
        case TERM_KEY_ENTER:
            key.type = FEP_KEY_ENTER;
            break;
        case TERM_KEY_ESC:
            key.type = FEP_KEY_ESC;
            break;
        case TERM_KEY_BACKSPACE:
            key.type = FEP_KEY_BACKSPACE;
            break;
        case TERM_KEY_LEFT:
            key.type = FEP_KEY_LEFT;
            break;
        case TERM_KEY_RIGHT:
            key.type = FEP_KEY_RIGHT;
            break;
        case TERM_KEY_TOGGLE:
            key.type = FEP_KEY_TOGGLE;
            break;
        case TERM_KEY_ASCII:
            key.type = FEP_KEY_ASCII_TOGGLE;
            break;
        default:
            have_key = false;
            break;
        }

        if (!have_key) {
            continue;
        }

        fep_handle_key(&f, key, &result);
        if (record != NULL) {
            session_write(record, key, &result);
        }

        document_append(&result);
        {
            fep_view view;

            fep_view_get(&f, &view);
            if ((result.committed_len > 0 && view.state == FEP_IDLE) ||
                (result.committed_len == 0 && key.type == FEP_KEY_ENTER &&
                 view.state == FEP_IDLE)) {
                document_newline();
            }

            if (plain_mode) {
            if (result.committed_len > 0) {
                write_chars(stdout, result.committed, result.committed_len);
                if (view.state == FEP_IDLE) {
                    printf("\n");
                }
                fflush(stdout);
            } else if (key.type == FEP_KEY_ENTER && view.state == FEP_IDLE) {
                printf("\n");
                fflush(stdout);
            }
            render_plain(&view);
            if (debug_mode) {
                print_debug_plain(&view, &dict);
            }
            } else {
                render_screen(&view, &dict);
            }
        }
    }

    term_restore();
    screen_restore();
    if (record != NULL) {
        fclose(record);
    }
    if (use_real) {
        skk_dict_close(&real_dict);
    }
    return 0;
}
