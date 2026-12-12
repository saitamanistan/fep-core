#include "core/romaji.h"

#include <stdbool.h>
#include <string.h>

#define HIRA_N 0x3093u
#define HIRA_SOKUON 0x3063u

typedef struct {
    const char *seq;
    fep_char kana[2];
    uint8_t kana_len;
} romaji_entry;

static const romaji_entry ROMAJI_TABLE[] = {
    /* vowels */
    {"a", {0x3042, 0}, 1}, {"i", {0x3044, 0}, 1}, {"u", {0x3046, 0}, 1},
    {"e", {0x3048, 0}, 1}, {"o", {0x304A, 0}, 1},

    /* k */
    {"ka", {0x304B, 0}, 1}, {"ki", {0x304D, 0}, 1}, {"ku", {0x304F, 0}, 1},
    {"ke", {0x3051, 0}, 1}, {"ko", {0x3053, 0}, 1},
    {"kya", {0x304D, 0x3083}, 2}, {"kyu", {0x304D, 0x3085}, 2},
    {"kyo", {0x304D, 0x3087}, 2},

    /* s */
    {"sa", {0x3055, 0}, 1}, {"si", {0x3057, 0}, 1},
    {"shi", {0x3057, 0}, 1}, {"su", {0x3059, 0}, 1},
    {"se", {0x305B, 0}, 1}, {"so", {0x305D, 0}, 1},
    {"sha", {0x3057, 0x3083}, 2}, {"shu", {0x3057, 0x3085}, 2},
    {"sho", {0x3057, 0x3087}, 2},
    {"sya", {0x3057, 0x3083}, 2}, {"syu", {0x3057, 0x3085}, 2},
    {"syo", {0x3057, 0x3087}, 2},

    /* t */
    {"ta", {0x305F, 0}, 1}, {"ti", {0x3061, 0}, 1},
    {"chi", {0x3061, 0}, 1}, {"tu", {0x3064, 0}, 1},
    {"te", {0x3066, 0}, 1}, {"to", {0x3068, 0}, 1}, {"tsu", {0x3064, 0}, 1},
    {"cha", {0x3061, 0x3083}, 2}, {"chu", {0x3061, 0x3085}, 2},
    {"cho", {0x3061, 0x3087}, 2},
    {"tya", {0x3061, 0x3083}, 2}, {"tyu", {0x3061, 0x3085}, 2},
    {"tyo", {0x3061, 0x3087}, 2},

    /* n (the bare "n" is handled separately) */
    {"na", {0x306A, 0}, 1}, {"ni", {0x306B, 0}, 1}, {"nu", {0x306C, 0}, 1},
    {"ne", {0x306D, 0}, 1}, {"no", {0x306E, 0}, 1},
    {"nya", {0x306B, 0x3083}, 2}, {"nyu", {0x306B, 0x3085}, 2},
    {"nyo", {0x306B, 0x3087}, 2},

    /* h */
    {"ha", {0x306F, 0}, 1}, {"hi", {0x3072, 0}, 1}, {"hu", {0x3075, 0}, 1},
    {"he", {0x3078, 0}, 1}, {"ho", {0x307B, 0}, 1},
    {"hya", {0x3072, 0x3083}, 2}, {"hyu", {0x3072, 0x3085}, 2},
    {"hyo", {0x3072, 0x3087}, 2},

    /* m */
    {"ma", {0x307E, 0}, 1}, {"mi", {0x307F, 0}, 1}, {"mu", {0x3080, 0}, 1},
    {"me", {0x3081, 0}, 1}, {"mo", {0x3082, 0}, 1},
    {"mya", {0x307F, 0x3083}, 2}, {"myu", {0x307F, 0x3085}, 2},
    {"myo", {0x307F, 0x3087}, 2},

    /* y */
    {"ya", {0x3084, 0}, 1}, {"yu", {0x3086, 0}, 1}, {"yo", {0x3088, 0}, 1},

    /* r */
    {"ra", {0x3089, 0}, 1}, {"ri", {0x308A, 0}, 1}, {"ru", {0x308B, 0}, 1},
    {"re", {0x308C, 0}, 1}, {"ro", {0x308D, 0}, 1},
    {"rya", {0x308A, 0x3083}, 2}, {"ryu", {0x308A, 0x3085}, 2},
    {"ryo", {0x308A, 0x3087}, 2},

    /* w */
    {"wa", {0x308F, 0}, 1}, {"wo", {0x3092, 0}, 1},

    /* g */
    {"ga", {0x304C, 0}, 1}, {"gi", {0x304E, 0}, 1}, {"gu", {0x3050, 0}, 1},
    {"ge", {0x3052, 0}, 1}, {"go", {0x3054, 0}, 1},
    {"gya", {0x304E, 0x3083}, 2}, {"gyu", {0x304E, 0x3085}, 2},
    {"gyo", {0x304E, 0x3087}, 2},

    /* z */
    {"za", {0x3056, 0}, 1}, {"zi", {0x3058, 0}, 1}, {"zu", {0x305A, 0}, 1},
    {"ze", {0x305C, 0}, 1}, {"zo", {0x305E, 0}, 1},
    {"zya", {0x3058, 0x3083}, 2}, {"zyu", {0x3058, 0x3085}, 2},
    {"zyo", {0x3058, 0x3087}, 2},

    /* j */
    {"ja", {0x3058, 0x3083}, 2}, {"ji", {0x3058, 0}, 1},
    {"ju", {0x3058, 0x3085}, 2}, {"je", {0x3058, 0x3047}, 2},
    {"jo", {0x3058, 0x3087}, 2},

    /* d */
    {"da", {0x3060, 0}, 1}, {"di", {0x3062, 0}, 1}, {"du", {0x3065, 0}, 1},
    {"de", {0x3067, 0}, 1}, {"do", {0x3069, 0}, 1},
    {"dya", {0x3062, 0x3083}, 2}, {"dyu", {0x3062, 0x3085}, 2},
    {"dyo", {0x3062, 0x3087}, 2},

    /* b */
    {"ba", {0x3070, 0}, 1}, {"bi", {0x3073, 0}, 1}, {"bu", {0x3076, 0}, 1},
    {"be", {0x3079, 0}, 1}, {"bo", {0x307C, 0}, 1},
    {"bya", {0x3073, 0x3083}, 2}, {"byu", {0x3073, 0x3085}, 2},
    {"byo", {0x3073, 0x3087}, 2},

    /* p */
    {"pa", {0x3071, 0}, 1}, {"pi", {0x3074, 0}, 1}, {"pu", {0x3077, 0}, 1},
    {"pe", {0x307A, 0}, 1}, {"po", {0x307D, 0}, 1},
    {"pya", {0x3074, 0x3083}, 2}, {"pyu", {0x3074, 0x3085}, 2},
    {"pyo", {0x3074, 0x3087}, 2},

    /* f */
    {"fa", {0x3075, 0x3041}, 2}, {"fi", {0x3075, 0x3043}, 2},
    {"fu", {0x3075, 0}, 1}, {"fe", {0x3075, 0x3047}, 2},
    {"fo", {0x3075, 0x3049}, 2},

    /* v */
    {"va", {0x3094, 0x3041}, 2}, {"vi", {0x3094, 0x3043}, 2},
    {"vu", {0x3094, 0}, 1}, {"ve", {0x3094, 0x3047}, 2},
    {"vo", {0x3094, 0x3049}, 2},

    /* small kana (x / l prefixes) */
    {"xa", {0x3041, 0}, 1}, {"xi", {0x3043, 0}, 1}, {"xu", {0x3045, 0}, 1},
    {"xe", {0x3047, 0}, 1}, {"xo", {0x3049, 0}, 1},
    {"xya", {0x3083, 0}, 1}, {"xyu", {0x3085, 0}, 1},
    {"xyo", {0x3087, 0}, 1}, {"xtu", {0x3063, 0}, 1},
    {"xtsu", {0x3063, 0}, 1}, {"xwa", {0x308E, 0}, 1},
    {"la", {0x3041, 0}, 1}, {"li", {0x3043, 0}, 1}, {"lu", {0x3045, 0}, 1},
    {"le", {0x3047, 0}, 1}, {"lo", {0x3049, 0}, 1},
    {"lya", {0x3083, 0}, 1}, {"lyu", {0x3085, 0}, 1},
    {"lyo", {0x3087, 0}, 1}, {"ltu", {0x3063, 0}, 1},
    {"ltsu", {0x3063, 0}, 1}, {"lwa", {0x308E, 0}, 1}
};

static const size_t ROMAJI_TABLE_LEN =
    sizeof ROMAJI_TABLE / sizeof ROMAJI_TABLE[0];

static bool is_vowel(char c)
{
    return c == 'a' || c == 'i' || c == 'u' || c == 'e' || c == 'o';
}

static bool is_sokuon_consonant(char c)
{
    switch (c) {
    case 'k':
    case 's':
    case 't':
    case 'c':
    case 'p':
    case 'g':
    case 'z':
    case 'd':
    case 'b':
    case 'f':
    case 'h':
    case 'm':
    case 'r':
        return true;
    default:
        return false;
    }
}

static const romaji_entry *find_exact(const char *s)
{
    size_t i;

    for (i = 0; i < ROMAJI_TABLE_LEN; i++) {
        if (strcmp(ROMAJI_TABLE[i].seq, s) == 0) {
            return &ROMAJI_TABLE[i];
        }
    }
    return NULL;
}

static bool has_longer_prefix(const char *s)
{
    size_t len = strlen(s);
    size_t i;

    for (i = 0; i < ROMAJI_TABLE_LEN; i++) {
        const char *seq = ROMAJI_TABLE[i].seq;
        if (strlen(seq) > len && strncmp(seq, s, len) == 0) {
            return true;
        }
    }
    return false;
}

static size_t emit_kana(const romaji_entry *e, fep_char *out, size_t n,
                        size_t cap)
{
    size_t i;

    for (i = 0; i < e->kana_len; i++) {
        if (n < cap) {
            out[n] = e->kana[i];
            n++;
        }
    }
    return n;
}

/* Emit every sequence in the pending buffer that can no longer grow. */
static size_t emit_ready(romaji_state *st, fep_char *out, size_t n, size_t cap)
{
    for (;;) {
        const romaji_entry *e;

        if (st->pending_len == 0) {
            break;
        }

        e = find_exact(st->pending);
        if (e != NULL && !has_longer_prefix(st->pending)) {
            n = emit_kana(e, out, n, cap);
            st->pending_len = 0;
            st->pending[0] = '\0';
            break;
        }
        if (has_longer_prefix(st->pending)) {
            break;
        }

        /* Unknown sequence: pass the first character through as ASCII. */
        if (n < cap) {
            out[n] = (fep_char)(unsigned char)st->pending[0];
            n++;
        }
        memmove(st->pending, st->pending + 1, st->pending_len);
        st->pending_len--;
    }
    return n;
}

void romaji_init(romaji_state *st)
{
    st->pending_len = 0;
    st->pending[0] = '\0';
}

size_t romaji_feed(romaji_state *st, char c, fep_char *out, size_t cap)
{
    size_t n = 0;

    if (c < 'a' || c > 'z') {
        n = romaji_flush(st, out, cap);
        if (n < cap) {
            out[n] = (fep_char)(unsigned char)c;
            n++;
        }
        return n;
    }

    if (st->pending_len == 1 && st->pending[0] == 'n') {
        if (c == 'n') {
            st->pending[1] = 'n';
            st->pending_len = 2;
            st->pending[2] = '\0';
            return 0;
        }
        if (!is_vowel(c) && c != 'y') {
            if (n < cap) {
                out[n] = HIRA_N;
                n++;
            }
            st->pending_len = 0;
            st->pending[0] = '\0';
        }
    } else if (st->pending_len == 2 && st->pending[0] == 'n' &&
               st->pending[1] == 'n') {
        if (n < cap) {
            out[n] = HIRA_N;
            n++;
        }
        if (is_vowel(c) || c == 'y') {
            st->pending[0] = 'n';
            st->pending_len = 1;
            st->pending[1] = '\0';
        } else {
            st->pending_len = 0;
            st->pending[0] = '\0';
        }
    }

    if ((size_t)st->pending_len + 1 >= sizeof st->pending) {
        n += romaji_flush(st, out + n, n < cap ? cap - n : 0);
        if (n >= cap) {
            return n;
        }
    }

    st->pending[st->pending_len] = c;
    st->pending_len++;
    st->pending[st->pending_len] = '\0';

    if (st->pending_len >= 2 &&
        st->pending[st->pending_len - 1] ==
            st->pending[st->pending_len - 2] &&
        is_sokuon_consonant(c)) {
        if (n < cap) {
            out[n] = HIRA_SOKUON;
            n++;
        }
        st->pending[0] = c;
        st->pending_len = 1;
        st->pending[1] = '\0';
        return n;
    }

    return emit_ready(st, out, n, cap);
}

size_t romaji_flush(romaji_state *st, fep_char *out, size_t cap)
{
    size_t n = 0;

    while (st->pending_len > 0) {
        const romaji_entry *e;
        fep_char kana;
        bool have_kana = true;

        if (st->pending_len == 1 && st->pending[0] == 'n') {
            kana = HIRA_N;
            st->pending_len = 0;
            st->pending[0] = '\0';
        } else if (st->pending_len == 2 && st->pending[0] == 'n' &&
                   st->pending[1] == 'n') {
            kana = HIRA_N;
            st->pending_len = 0;
            st->pending[0] = '\0';
        } else {
            e = find_exact(st->pending);
            if (e != NULL) {
                size_t i;
                for (i = 0; i < e->kana_len; i++) {
                    if (n < cap) {
                        out[n] = e->kana[i];
                        n++;
                    }
                }
                st->pending_len = 0;
                st->pending[0] = '\0';
                have_kana = false;
            } else {
                kana = (fep_char)(unsigned char)st->pending[0];
                memmove(st->pending, st->pending + 1, st->pending_len);
                st->pending_len--;
            }
        }

        if (have_kana) {
            if (n < cap) {
                out[n] = kana;
                n++;
            }
        }
    }
    return n;
}

const char *romaji_pending(const romaji_state *st)
{
    return st->pending;
}

bool romaji_is_prefix(const char *s)
{
    return find_exact(s) != NULL || has_longer_prefix(s);
}
