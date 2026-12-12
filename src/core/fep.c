#include "core/fep.h"

#include <string.h>

#include "core/convert.h"
#include "core/grammar.h"
#include "core/utf8.h"

static void cancel_conversion(fep *f);
static bool is_literal_ascii(const fep *f, size_t i);

static void append_committed(fep_result *out, const fep_char *text, size_t len)
{
    size_t room = FEP_INPUT_MAX_CHARS - out->committed_len;

    if (len > room) {
        len = room;
    }
    memcpy(out->committed + out->committed_len, text, len * sizeof(fep_char));
    out->committed_len += len;
}

static void input_append(fep *f, const fep_char *text, size_t len,
                         const char *romaji_text)
{
    size_t room = FEP_INPUT_MAX_CHARS - f->input_len;
    size_t i;

    if (len > room) {
        len = room;
    }
    memcpy(f->input + f->input_len, text, len * sizeof(fep_char));
    for (i = 0; i < len; i++) {
        const char *src = i == 0 && romaji_text != NULL ? romaji_text : "";
        size_t n = strlen(src);

        if (n >= FEP_ROMAJI_TEXT_MAX) {
            n = FEP_ROMAJI_TEXT_MAX - 1;
        }
        memcpy(f->romaji_text[f->input_len + i], src, n);
        f->romaji_text[f->input_len + i][n] = '\0';
        f->romaji_text_len[f->input_len + i] = (uint8_t)n;
    }
    f->input_len += len;
}

static void reset_composition(fep *f)
{
    f->input_len = 0;
    f->convert_len = 0;
    f->lookahead_len = 0;
    f->span_first = 0;
    f->span_second = 0;
    f->prefer_okurigana = false;
    f->kana_first = false;
    f->has_candidate = false;
    f->candidate_len = 0;
    f->candidate_count = 0;
    f->candidate_index = 0;
    f->pending_text_len = 0;
    f->pending_text[0] = '\0';
    f->ascii_run = false;
    romaji_init(&f->romaji);
}

static void flush_romaji(fep *f)
{
    fep_char tmp[8];
    size_t n = romaji_flush(&f->romaji, tmp, sizeof tmp / sizeof tmp[0]);

    if (n > 0) {
        input_append(f, tmp, n, f->pending_text);
        f->pending_text_len = 0;
        f->pending_text[0] = '\0';
    }
}

/* Japanese punctuation from ASCII keys while FEP is on. */
static fep_char map_punctuation(char ch)
{
    switch (ch) {
    case ',':
        return 0x3001; /* 、 */
    case '.':
        return 0x3002; /* 。 */
    case '?':
        return 0xFF1F; /* ？ */
    case '!':
        return 0xFF01; /* ！ */
    case '-':
        return 0x30FC; /* ー */
    default:
        return 0;
    }
}

/* Clause terminators. A conversion span never crosses one. */
static bool is_boundary_char(fep_char c)
{
    switch (c) {
    case 0x3001: /* 、 */
    case 0x3002: /* 。 */
    case 0xFF1F: /* ？ */
    case 0xFF01: /* ！ */
    case 0x0021: /* ! */
    case 0x003F: /* ? */
    case 0x002E: /* . */
    case 0x002C: /* , */
        return true;
    default:
        return false;
    }
}

static bool is_upper_ascii(char c)
{
    return c >= 'A' && c <= 'Z';
}

/* Appends one literal ASCII character (no romaji conversion). */
static void feed_literal(fep *f, char ch)
{
    fep_char c = (fep_char)(unsigned char)ch;
    char text[2];

    text[0] = ch;
    text[1] = '\0';
    input_append(f, &c, 1, text);
    f->state = FEP_INPUT;
}

static void feed_char(fep *f, char ch)
{
    fep_char mapped;
    fep_char kana[4];
    size_t n;

    /* ASCII mode: keystrokes stay literal, so English words are looked up as
     * words instead of being turned into kana. */
    if (f->ascii_mode) {
        char text[2];

        if (ch < 0x21 || ch > 0x7E) {
            return;
        }
        text[0] = ch;
        text[1] = '\0';
        mapped = (fep_char)(unsigned char)ch;
        input_append(f, &mapped, 1, text);
        f->state = FEP_INPUT;
        return;
    }

    mapped = map_punctuation(ch);

    if (mapped != 0) {
        char text[2];

        flush_romaji(f);
        text[0] = ch;
        text[1] = '\0';
        input_append(f, &mapped, 1, text);
        f->state = FEP_INPUT;
        return;
    }

    /* Japanese input never uses uppercase letters, so an uppercase keystroke
     * starts an English word immediately. It stays ASCII until a delimiter
     * (space, punctuation) or the mode toggle. */
    if (is_upper_ascii(ch)) {
        flush_romaji(f);
        f->ascii_run = true;
        feed_literal(f, ch);
        return;
    }

    if ((size_t)f->pending_text_len + 1 < sizeof f->pending_text) {
        f->pending_text[f->pending_text_len++] = ch;
        f->pending_text[f->pending_text_len] = '\0';
    }

    n = romaji_feed(&f->romaji, ch, kana, sizeof kana / sizeof kana[0]);
    if (n > 0) {
        input_append(f, kana, n, f->pending_text);
        f->pending_text_len = 0;
        f->pending_text[0] = '\0';
    }
    f->state = FEP_INPUT;
}

static void select_candidate(fep *f)
{
    if (f->candidate_count == 0) {
        f->candidate_len = 0;
        f->has_candidate = false;
        return;
    }
    if (f->candidate_index >= f->candidate_count) {
        f->candidate_index = 0;
    }
    f->candidate_len = f->candidate_lengths[f->candidate_index];
    memcpy(f->candidate, f->candidates[f->candidate_index],
           f->candidate_len * sizeof(fep_char));
    f->has_candidate = f->candidate_len > 0;
}

/* Appends one candidate unless it is empty, too long, or a duplicate. */
static void add_candidate(fep *f, const fep_char *text, size_t len)
{
    size_t i;

    if (len == 0 || len > FEP_CANDIDATE_MAX_CHARS ||
        f->candidate_count >= FEP_CANDIDATE_LIST_MAX) {
        return;
    }
    for (i = 0; i < f->candidate_count; i++) {
        if (f->candidate_lengths[i] == len &&
            memcmp(f->candidates[i], text, len * sizeof(fep_char)) == 0) {
            return;
        }
    }
    memcpy(f->candidates[f->candidate_count], text, len * sizeof(fep_char));
    f->candidate_lengths[f->candidate_count] = len;
    f->candidate_count++;
}

/* Sokuon/hatsuon rows are excluded: they never begin okurigana. */
static fep_char kana_consonant(fep_char c)
{
    switch (c) {
    case 0x3042: return 'a'; /* あ */
    case 0x3044: return 'i'; /* い */
    case 0x3046: return 'u'; /* う */
    case 0x3048: return 'e'; /* え */
    case 0x304A: return 'o'; /* お */

    case 0x304B: case 0x304D: case 0x304F: case 0x3051: case 0x3053:
        return 'k'; /* か行 */
    case 0x304C: case 0x304E: case 0x3050: case 0x3052: case 0x3054:
        return 'g'; /* が行 */
    case 0x3055: case 0x3057: case 0x3059: case 0x305B: case 0x305D:
        return 's'; /* さ行 */
    case 0x3056: case 0x3058: case 0x305A: case 0x305C: case 0x305E:
        return 'z'; /* ざ行 */
    case 0x305F: case 0x3061: case 0x3064: case 0x3066: case 0x3068:
        return 't'; /* た行 */
    case 0x3060: case 0x3062: case 0x3065: case 0x3067: case 0x3069:
        return 'd'; /* だ行 */
    case 0x306A: case 0x306B: case 0x306C: case 0x306D: case 0x306E:
        return 'n'; /* な行 */
    case 0x306F: case 0x3072: case 0x3075: case 0x3078: case 0x307B:
        return 'h'; /* は行 */
    case 0x3070: case 0x3073: case 0x3076: case 0x3079: case 0x307C:
        return 'b'; /* ば行 */
    case 0x3071: case 0x3074: case 0x3077: case 0x307A: case 0x307D:
        return 'p'; /* ぱ行 */
    case 0x307E: case 0x307F: case 0x3080: case 0x3081: case 0x3082:
        return 'm'; /* ま行 */
    case 0x3084: case 0x3086: case 0x3088:
        return 'y'; /* や行 */
    case 0x3089: case 0x308A: case 0x308B: case 0x308C: case 0x308D:
        return 'r'; /* ら行 */
    case 0x308F: case 0x3092:
        return 'w'; /* わ行 */
    default:
        return 0;
    }
}

typedef struct {
    fep_char key[FEP_INPUT_MAX_CHARS];
    size_t key_len;
    fep_char suffix[4];
    size_t suffix_len;
} oku_variant;

#define SOKUON 0x3063  /* っ */
#define HATSUON 0x3093 /* ん */
#define KANA_TE 0x3066 /* て */
#define KANA_DE 0x3067 /* で */
#define KANA_I 0x3044  /* い */
#define KANA_SHI 0x3057 /* し */

static void add_variant(oku_variant *out, size_t *count, size_t max,
                        const fep_char *stem, size_t stem_len,
                        fep_char consonant, const fep_char *suffix,
                        size_t suffix_len)
{
    size_t i;

    if (*count >= max || stem_len + 1 > FEP_INPUT_MAX_CHARS) {
        return;
    }
    memcpy(out[*count].key, stem, stem_len * sizeof(fep_char));
    out[*count].key[stem_len] = consonant;
    out[*count].key_len = stem_len + 1;
    for (i = 0; i < suffix_len && i < 4; i++) {
        out[*count].suffix[i] = suffix[i];
    }
    out[*count].suffix_len = suffix_len;
    (*count)++;
}

/* Dictionary keys an okurigana reading can map to. Besides the simple
 * last-kana rule (かく -> かk), this expands sound changes:
 * へって -> へr, まって -> まt, よんで -> よm, かいて -> かk, いそいで -> いそg. */
static size_t oku_variants(const fep_char *reading, size_t len,
                           oku_variant *out, size_t max)
{
    size_t count = 0;
    fep_char last = reading[len - 1];
    fep_char consonant = kana_consonant(last);

    if (consonant != 0) {
        add_variant(out, &count, max, reading, len - 1, consonant, &last, 1);
    }

    if (len >= 3) {
        fep_char a = reading[len - 2];
        fep_char b = reading[len - 1];

        if (a == SOKUON && b == KANA_TE) { /* って: る/う/つ */
            static const fep_char cons[] = {'r', 't', 'u', 'w'};
            static const fep_char suf[] = {SOKUON, KANA_TE};
            size_t i;

            for (i = 0; i < sizeof cons / sizeof cons[0]; i++) {
                add_variant(out, &count, max, reading, len - 2, cons[i], suf,
                            2);
            }
        } else if (a == HATSUON && b == KANA_DE) { /* んで: む/ぶ/ぬ */
            static const fep_char cons[] = {'m', 'b', 'n'};
            static const fep_char suf[] = {HATSUON, KANA_DE};
            size_t i;

            for (i = 0; i < sizeof cons / sizeof cons[0]; i++) {
                add_variant(out, &count, max, reading, len - 2, cons[i], suf,
                            2);
            }
        } else if (a == KANA_I && b == KANA_TE) { /* いて: く */
            static const fep_char suf[] = {KANA_I, KANA_TE};

            add_variant(out, &count, max, reading, len - 2, 'k', suf, 2);
        } else if (a == KANA_I && b == KANA_DE) { /* いで: ぐ */
            static const fep_char suf[] = {KANA_I, KANA_DE};

            add_variant(out, &count, max, reading, len - 2, 'g', suf, 2);
        } else if (a == KANA_SHI && b == KANA_TE) { /* して: す */
            static const fep_char suf[] = {KANA_SHI, KANA_TE};

            add_variant(out, &count, max, reading, len - 2, 's', suf, 2);
        }
    }
    return count;
}

/* Okurigana candidates: look up the stem key (かk) and append the dropped
 * kana or sound-change suffix (書く, 減って). */
static size_t okurigana_candidates(
    fep *f, size_t offset, size_t len,
    fep_char out[FEP_CANDIDATE_LIST_MAX][FEP_CANDIDATE_MAX_CHARS],
    size_t out_len[FEP_CANDIDATE_LIST_MAX])
{
    oku_variant variants[8];
    size_t variant_count;
    size_t count = 0;
    size_t v;

    if (len < 2) {
        return 0;
    }
    variant_count = oku_variants(f->input + offset, len, variants, 8);

    for (v = 0; v < variant_count; v++) {
        size_t i;

        for (i = 0; i < FEP_CANDIDATE_LIST_MAX; i++) {
            const fep_char *candidate;
            size_t candidate_len = 0;
            size_t j;

            candidate = f->dict->candidate_at(
                f->dict->ctx, variants[v].key, variants[v].key_len, i,
                &candidate_len);
            if (candidate == NULL || candidate_len == 0) {
                break;
            }
            if (candidate_len + variants[v].suffix_len >
                FEP_CANDIDATE_MAX_CHARS) {
                continue;
            }
            if (count >= FEP_CANDIDATE_LIST_MAX) {
                return count;
            }
            for (j = 0; j < candidate_len; j++) {
                out[count][j] = candidate[j];
            }
            for (j = 0; j < variants[v].suffix_len; j++) {
                out[count][candidate_len + j] = variants[v].suffix[j];
            }
            out_len[count] = candidate_len + variants[v].suffix_len;
            count++;
        }
    }
    return count;
}

static bool candidate_exists(const fep_char (*list)[FEP_CANDIDATE_MAX_CHARS],
                              const size_t *lengths, size_t count,
                              const fep_char *text, size_t len)
{
    size_t i;

    for (i = 0; i < count; i++) {
        if (lengths[i] == len &&
            memcmp(list[i], text, len * sizeof(fep_char)) == 0) {
            return true;
        }
    }
    return false;
}

/* Places 無変換 / カタカナ / lower / upper near the top:
 * - first when kana is clearly wanted (punctuation follows, no dictionary hit)
 * - otherwise right after the first dictionary candidate, so Enter keeps the
 *   dictionary choice and one Space reaches the kana surface. */
static void insert_specials(fep *f, size_t total)
{
    static fep_char specials[4][FEP_CANDIDATE_MAX_CHARS];
    static size_t special_len[4];
    static fep_char out[FEP_CANDIDATE_LIST_MAX][FEP_CANDIDATE_MAX_CHARS];
    static size_t out_len[FEP_CANDIDATE_LIST_MAX];
    size_t special_count = 0;
    size_t pos;
    size_t out_count = 0;
    size_t i;

    if (total > FEP_CANDIDATE_MAX_CHARS) {
        total = FEP_CANDIDATE_MAX_CHARS;
    }

    /* 無変換 */
    memcpy(specials[special_count], f->input, total * sizeof(fep_char));
    special_len[special_count++] = total;

    /* カタカナ */
    for (i = 0; i < total; i++) {
        fep_char c = f->input[i];

        if (c >= 0x3041 && c <= 0x3096) {
            c += 0x60;
        }
        specials[special_count][i] = c;
    }
    special_len[special_count++] = total;

    /* original keystrokes, lower then upper */
    {
        char letters[512];
        size_t letters_len = 0;

        letters[0] = '\0';
        for (i = 0; i < total && i < f->input_len; i++) {
            size_t n = f->romaji_text_len[i];

            if (letters_len + n + 1 >= sizeof letters) {
                break;
            }
            memcpy(letters + letters_len, f->romaji_text[i], n);
            letters_len += n;
            letters[letters_len] = '\0';
        }
        if (letters_len > 0) {
            size_t n = fep_utf8_to_chars((const uint8_t *)letters, letters_len,
                                         specials[special_count],
                                         FEP_CANDIDATE_MAX_CHARS);
            if (n > 0) {
                special_len[special_count++] = n;
            }

            {
                char upper[512];
                size_t k;

                for (k = 0; k <= letters_len; k++) {
                    char c = letters[k];
                    upper[k] =
                        (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
                }
                if (strcmp(upper, letters) != 0) {
                    n = fep_utf8_to_chars((const uint8_t *)upper, letters_len,
                                          specials[special_count],
                                          FEP_CANDIDATE_MAX_CHARS);
                    if (n > 0) {
                        special_len[special_count++] = n;
                    }
                }
            }
        }
    }

    pos = (f->kana_first || f->candidate_count == 0) ? 0 : 1;
    if (pos > f->candidate_count) {
        pos = f->candidate_count;
    }

    /* dictionary prefix */
    for (i = 0; i < pos && out_count < FEP_CANDIDATE_LIST_MAX; i++) {
        memcpy(out[out_count], f->candidates[i],
               f->candidate_lengths[i] * sizeof(fep_char));
        out_len[out_count++] = f->candidate_lengths[i];
    }

    /* specials, skipping duplicates already present */
    for (i = 0; i < special_count && out_count < FEP_CANDIDATE_LIST_MAX; i++) {
        if (candidate_exists(f->candidates, f->candidate_lengths,
                             f->candidate_count, specials[i],
                             special_len[i]) ||
            candidate_exists(out, out_len, out_count, specials[i],
                             special_len[i])) {
            continue;
        }
        memcpy(out[out_count], specials[i],
               special_len[i] * sizeof(fep_char));
        out_len[out_count++] = special_len[i];
    }

    /* remaining dictionary candidates */
    for (i = pos; i < f->candidate_count && out_count < FEP_CANDIDATE_LIST_MAX;
         i++) {
        memcpy(out[out_count], f->candidates[i],
               f->candidate_lengths[i] * sizeof(fep_char));
        out_len[out_count++] = f->candidate_lengths[i];
    }

    for (i = 0; i < out_count; i++) {
        memcpy(f->candidates[i], out[i], out_len[i] * sizeof(fep_char));
        f->candidate_lengths[i] = out_len[i];
    }
    f->candidate_count = out_count;
}

static void build_candidates(fep *f, size_t first_len, size_t second_len,
                             bool prefer_okurigana)
{
    static fep_char exact[FEP_CANDIDATE_LIST_MAX][FEP_CANDIDATE_MAX_CHARS];
    static size_t exact_len[FEP_CANDIDATE_LIST_MAX];
    static fep_char oku[FEP_CANDIDATE_LIST_MAX][FEP_CANDIDATE_MAX_CHARS];
    static size_t oku_len[FEP_CANDIDATE_LIST_MAX];
    static fep_char composition[FEP_CANDIDATE_MAX_CHARS];
    size_t total = first_len + second_len;
    size_t composition_len = 0;
    size_t exact_count = 0;
    size_t oku_count;
    size_t i;

    f->candidate_count = 0;
    f->candidate_index = 0;

    if (f->dict->candidate_at == NULL) {
        return;
    }

    for (i = 0; i < FEP_CANDIDATE_LIST_MAX; i++) {
        const fep_char *candidate;
        size_t candidate_len = 0;

        candidate = f->dict->candidate_at(
            f->dict->ctx, f->span_ascii ? f->ascii_key : f->input, total, i,
            &candidate_len);
        if (candidate == NULL || candidate_len == 0) {
            break;
        }
        memcpy(exact[exact_count], candidate,
               candidate_len * sizeof(fep_char));
        exact_len[exact_count] = candidate_len;
        exact_count++;
    }

    oku_count = okurigana_candidates(f, 0, total, oku, oku_len);

    /* Compose a word with a following particle (きょう+は -> 今日は). */
    if (second_len == 1 && f->dict->contains(f->dict->ctx, f->input, first_len) &&
        grammar_is_particle(f->input[first_len]) &&
        f->dict->contains(f->dict->ctx, f->input + first_len, second_len)) {
        size_t k;

        for (k = 0; k < 2; k++) {
            size_t offset = k == 0 ? 0 : first_len;
            size_t len = k == 0 ? first_len : second_len;
            const fep_char *candidate = NULL;
            size_t candidate_len = 0;
            size_t j;

            /* Particles keep their kana surface. */
            if (len > 1) {
                candidate = f->dict->candidate_at(
                    f->dict->ctx, f->input + offset, len, 0, &candidate_len);
            }
            if (candidate == NULL) {
                candidate = f->input + offset;
                candidate_len = len;
            }
            if (composition_len + candidate_len >
                sizeof composition / sizeof composition[0]) {
                composition_len = 0;
                break;
            }
            for (j = 0; j < candidate_len; j++) {
                composition[composition_len++] = candidate[j];
            }
        }
    }

    /* Ordering:
     * - Okurigana first when the exact key is rare (0-2 candidates), because
     *   a verb reading like よみ should not default to 黄泉, and きょうは
     *   should reach 今日は.
     * - Otherwise the first exact candidate stays first (かく -> 核) and the
     *   okurigana forms follow.
     * - The word+particle composition is a fallback when the dictionary has no
     *   okurigana entry for that reading. */
    /* Reserve the last slots for 無変換 / カタカナ / lower / upper. */
    const size_t dict_cap = FEP_CANDIDATE_LIST_MAX - 4;

    if (oku_count > 0 && (prefer_okurigana || exact_count <= 2)) {
        for (i = 0; i < oku_count && f->candidate_count < dict_cap; i++) {
            add_candidate(f, oku[i], oku_len[i]);
        }
    }
    if (composition_len > 0 && f->candidate_count < dict_cap) {
        add_candidate(f, composition, composition_len);
    }

    if (oku_count > 0 && exact_count > 2 && !prefer_okurigana) {
        add_candidate(f, exact[0], exact_len[0]);
        for (i = 0; i < oku_count && f->candidate_count < dict_cap; i++) {
            add_candidate(f, oku[i], oku_len[i]);
        }
        for (i = 1; i < exact_count && f->candidate_count < dict_cap; i++) {
            add_candidate(f, exact[i], exact_len[i]);
        }
        insert_specials(f, total);
        return;
    }

    for (i = 0; i < exact_count && f->candidate_count < dict_cap; i++) {
        add_candidate(f, exact[i], exact_len[i]);
    }
    if (!(oku_count > 0 && (prefer_okurigana || exact_count <= 2))) {
        for (i = 0; i < oku_count && f->candidate_count < dict_cap; i++) {
            add_candidate(f, oku[i], oku_len[i]);
        }
    }
    insert_specials(f, total);
}

static void build_exact_candidates(fep *f, size_t length)
{
    size_t i;

    f->candidate_count = 0;
    f->candidate_index = 0;

    if (f->dict->candidate_at == NULL) {
        return;
    }
    for (i = 0; i < FEP_CANDIDATE_LIST_MAX; i++) {
        const fep_char *candidate;
        size_t candidate_len = 0;

        candidate = f->dict->candidate_at(f->dict->ctx, f->input, length, i,
                                          &candidate_len);
        if (candidate == NULL || candidate_len == 0) {
            break;
        }
        add_candidate(f, candidate, candidate_len);
    }

    /* Even without a dictionary hit the span keeps 無変換 / カタカナ / 英字. */
    insert_specials(f, length);
}

static void research(fep *f, size_t length)
{
    if (length == f->span_first + f->span_second) {
        build_candidates(f, f->span_first, f->span_second,
                         f->prefer_okurigana);
    } else {
        build_exact_candidates(f, length);
    }
    select_candidate(f);
}

static size_t longest_exact(fep *f, size_t limit)
{
    size_t max_len = limit < FEP_BUNSETSU_MAX_READING
                         ? limit
                         : FEP_BUNSETSU_MAX_READING;
    size_t len;

    for (len = max_len; len >= 1; len--) {
        if (f->dict->contains(f->dict->ctx, f->input, len)) {
            return len;
        }
    }
    return 0;
}

/* Longest "word + particle" split, or 0 when none applies. */
static size_t particle_split_first(fep *f, size_t limit)
{
    size_t max_first = limit > 0 ? limit - 1 : 0;
    size_t first;
    size_t best = 0;

    if (max_first > FEP_BUNSETSU_MAX_READING) {
        max_first = FEP_BUNSETSU_MAX_READING;
    }
    for (first = 1; first <= max_first; first++) {
        if (!grammar_particle_attaches(f->input[first])) {
            continue;
        }
        if (!f->dict->contains(f->dict->ctx, f->input, first)) {
            continue;
        }
        if (!f->dict->contains(f->dict->ctx, f->input + first, 1)) {
            continue;
        }
        best = first;
    }
    return best;
}

/* Counts up to two exact candidates, enough to tell a lone phrase entry from a
 * word with alternatives. */
static size_t count_exact(fep *f, size_t length)
{
    size_t count = 0;

    while (count < 2) {
        size_t candidate_len = 0;
        const fep_char *candidate =
            f->dict->candidate_at(f->dict->ctx, f->input, length, count,
                                  &candidate_len);
        if (candidate == NULL || candidate_len == 0) {
            break;
        }
        count++;
    }
    return count;
}

/* Longest span that matches an okurigana key (よむ -> よm), within `limit`. */
static size_t longest_okurigana(fep *f, size_t limit)
{
    oku_variant variants[8];
    size_t max_len = limit < FEP_BUNSETSU_MAX_READING
                         ? limit
                         : FEP_BUNSETSU_MAX_READING;
    size_t len;

    for (len = max_len; len >= 2; len--) {
        size_t n = oku_variants(f->input, len, variants, 8);
        size_t i;

        for (i = 0; i < n; i++) {
            if (f->dict->contains(f->dict->ctx, variants[i].key,
                                  variants[i].key_len)) {
                return len;
            }
        }
    }
    return 0;
}

static bool starts_with_auxiliary(const fep_char *input, size_t len)
{
    /* Kana-preferred words (たい, ない, ...) still enter CONVERT so their kana
     * surface can be shown as candidate 1. Plain auxiliaries (です, ます)
     * stay as kana input. */
    return grammar_auxiliary(input, len, NULL) >= 2 &&
           grammar_kana_word(input, len) == 0;
}

static size_t kana_only_prefix(const fep_char *input, size_t len)
{
    return grammar_kana_word(input, len);
}

/* Earliest position (>= 2) where an auxiliary or kana-preferred word starts,
 * or 0. Treats たい/ない as attachable endings, so いきたい splits as
 * いき + たい. */
static size_t attachable_start(const fep_char *input, size_t len)
{
    size_t i;

    for (i = 2; i + 1 < len; i++) {
        if (grammar_auxiliary(input + i, len - i, NULL) >= 2 ||
            grammar_kana_word(input + i, len - i) > 0) {
            return i;
        }
    }
    return 0;
}

/* True when input[i] was typed literally (uppercase/symbol), so the buffer
 * already holds the ASCII text the user typed. */
static void drop_front(fep *f, size_t n)
{
    size_t rest;

    if (n > f->input_len) {
        n = f->input_len;
    }
    rest = f->input_len - n;
    if (rest > 0) {
        memmove(f->input, f->input + n, rest * sizeof(fep_char));
        memmove(f->romaji_text, f->romaji_text + n,
                rest * sizeof f->romaji_text[0]);
        memmove(f->romaji_text_len, f->romaji_text_len + n,
                rest * sizeof f->romaji_text_len[0]);
    }
    f->input_len = rest;
}

/* Commits a leading ASCII run (English word) and a following particle. */
static void pass_leading_ascii(fep *f, fep_result *out)
{
    bool committed_ascii = false;

    while (f->input_len > 0 && is_literal_ascii(f, 0)) {
        append_committed(out, f->input, 1);
        drop_front(f, 1);
        committed_ascii = true;
    }
    if (committed_ascii && f->input_len > 1 &&
        grammar_is_particle(f->input[0])) {
        append_committed(out, f->input, 1);
        drop_front(f, 1);
    }
}

static bool is_literal_ascii(const fep *f, size_t i)
{
    return f->input[i] >= 0x20 && f->input[i] <= 0x7E &&
           f->romaji_text_len[i] == 1 &&
           (unsigned char)f->romaji_text[i][0] == (unsigned char)f->input[i];
}

static bool is_small_kana(fep_char c)
{
    switch (c) {
    case 0x3041: /* ぁ */
    case 0x3043: /* ぃ */
    case 0x3045: /* ぅ */
    case 0x3047: /* ぇ */
    case 0x3049: /* ぉ */
    case 0x3063: /* っ */
    case 0x3083: /* ゃ */
    case 0x3085: /* ゅ */
    case 0x3087: /* ょ */
    case 0x308E: /* ゎ */
        return true;
    default:
        return false;
    }
}

static void start_convert(fep *f)
{
    size_t limit = 0;
    size_t exact_len;
    size_t split_first;
    bool use_split = false;
    bool aux_span = false;

    if (f->input_len == 0) {
        return;
    }

    /* A conversion span never crosses punctuation. */
    while (limit < f->input_len && !is_boundary_char(f->input[limit])) {
        limit++;
    }
    if (limit == 0) {
        return;
    }

    /* A lone particle stays as kana; converting は to 葉 by default is wrong. */
    if (limit == 1 && grammar_is_particle(f->input[0])) {
        return;
    }
    if (starts_with_auxiliary(f->input, limit)) {
        return;
    }

    f->kana_first = false;
    f->span_ascii = false;

    exact_len = longest_exact(f, limit);
    split_first = particle_split_first(f, limit);

    /* Kana-preferred words keep their reading as candidate 1. */
    {
        size_t kana_len = kana_only_prefix(f->input, limit);

        if (kana_len > 0) {
            exact_len = kana_len;
            split_first = 0;
            f->kana_first = true;
        }
    }

    /* Verb + auxiliary (いき + ます): stop the span before the auxiliary and
     * prefer the okurigana form, so いきます -> 行き + ます rather than 息ま. */
    {
        size_t aux_at = attachable_start(f->input, limit);

        if (aux_at >= 2) {
            size_t oku_at = longest_okurigana(f, aux_at);

            if (oku_at > 0 && oku_at == aux_at) {
                exact_len = oku_at;
                split_first = 0;
                aux_span = true;
            }
        }
    }

    {
        size_t oku_len = longest_okurigana(f, limit);

        if (oku_len > exact_len && split_first == 0 && !aux_span) {
            exact_len = oku_len;
        } else if (oku_len > 0 && oku_len < exact_len &&
                   count_exact(f, exact_len) == 1) {
            /* A lone long entry (かきます -> 下記) usually hides a verb + suffix
             * split (書き + ます). Prefer the shorter okurigana span then. */
            exact_len = oku_len;
        }
    }

    /* Take the particle split when it reaches farther than the single key, or
     * ties while the single key has only one candidate (きょうは -> 今日は).
     * A word with alternatives keeps dictionary order (たなか -> 田中). */
    if (split_first > 0) {
        size_t split_total = split_first + 1;

        if (exact_len == 0 || split_total > exact_len) {
            use_split = true;
        } else if (split_total == exact_len &&
                   count_exact(f, exact_len) == 1) {
            use_split = true;
        }
    }

    if (use_split) {
        f->span_first = split_first;
        f->span_second = 1;
    } else if (exact_len > 0) {
        f->span_first = exact_len;
        f->span_second = 0;
    } else if (f->ascii_mode) {
        /* No dictionary hit: keep the whole ASCII run as one word. */
        f->span_first = limit;
        f->span_second = 0;
    } else {
        return;
    }

    f->convert_len = f->span_first + f->span_second;
    f->lookahead_len = f->span_second;

    /* A one-character span followed by a small kana is the start of a longer
     * word (ばっちり): converting ば -> 場 is wrong, so keep the kana. */
    if (f->convert_len == 1 && f->convert_len < f->input_len &&
        is_small_kana(f->input[f->convert_len])) {
        f->convert_len = 0;
        f->lookahead_len = 0;
        f->span_first = 0;
        f->span_second = 0;
        return;
    }

    /* When punctuation follows the span, the reading itself is very likely
     * correct (ろう。), so put 無変換 first. */
    if (!f->kana_first && f->convert_len < f->input_len &&
        is_boundary_char(f->input[f->convert_len])) {
        f->kana_first = true;
    }
    {
        fep_attach kind = FEP_ATTACH_NONE;

        f->prefer_okurigana = aux_span;
        if (f->convert_len < limit &&
            grammar_auxiliary(f->input + f->convert_len,
                              limit - f->convert_len, &kind) >= 2 &&
            (kind == FEP_ATTACH_RENYOU || kind == FEP_ATTACH_MIZEN)) {
            f->prefer_okurigana = true;
        }
    }
    build_candidates(f, f->span_first, f->span_second, f->prefer_okurigana);

    /* Nothing to choose from: leave the kana as input rather than converting
     * it into an unrelated word. */
    if (f->candidate_count == 0) {
        f->convert_len = 0;
        f->lookahead_len = 0;
        f->span_first = 0;
        f->span_second = 0;
        return;
    }

    select_candidate(f);
    f->state = FEP_CONVERT;
}

/* Enter on a conversion commits only the current span, then selects the next
 * bunsetsu automatically. */
static void continue_after_commit(fep *f)
{
    f->convert_len = 0;
    f->lookahead_len = 0;
    f->span_first = 0;
    f->span_second = 0;
    f->prefer_okurigana = false;
    f->kana_first = false;
    f->has_candidate = false;
    f->candidate_len = 0;
    f->candidate_count = 0;
    f->candidate_index = 0;
    f->state = f->input_len > 0 ? FEP_INPUT : FEP_IDLE;

    if (f->input_len > 0) {
        start_convert(f);
    }
}

/* Resizes the span and re-searches. If the new length has no candidates,
 * keep the previous span (spec: do not lose the selection). */
static void resize_span(fep *f, size_t new_len)
{
    size_t old_len = f->convert_len;

    if (new_len < 1 || new_len > f->input_len) {
        return;
    }
    research(f, new_len);
    if (f->candidate_count == 0) {
        research(f, old_len);
        return;
    }
    f->convert_len = new_len;
}

static void shrink_span(fep *f)
{
    if (f->convert_len <= 1) {
        cancel_conversion(f);
        return;
    }
    resize_span(f, f->convert_len - 1);
}

static void extend_span(fep *f)
{
    if (f->convert_len >= f->input_len) {
        return;
    }
    resize_span(f, f->convert_len + 1);
}

static void next_candidate(fep *f)
{
    if (f->candidate_count <= 1) {
        return;
    }
    f->candidate_index = (f->candidate_index + 1) % f->candidate_count;
    select_candidate(f);
}

static void commit_conversion(fep *f, fep_result *out)
{
    if (f->has_candidate) {
        append_committed(out, f->candidate, f->candidate_len);
    } else {
        append_committed(out, f->input, f->convert_len);
    }

    if (f->convert_len >= f->input_len) {
        f->input_len = 0;
    } else {
        drop_front(f, f->convert_len);
    }

    /* An English word after the converted span is passed through. */
    pass_leading_ascii(f, out);

    continue_after_commit(f);
}

static void cancel_conversion(fep *f)
{
    f->convert_len = 0;
    f->lookahead_len = 0;
    f->has_candidate = false;
    f->candidate_len = 0;
    f->candidate_count = 0;
    f->candidate_index = 0;
    f->state = FEP_INPUT;
}

static void handle_backspace(fep *f)
{
    if (f->romaji.pending_len > 0) {
        f->romaji.pending_len--;
        f->romaji.pending[f->romaji.pending_len] = '\0';
    } else if (f->input_len > 0) {
        f->input_len--;
    }

    if (f->input_len == 0 && f->romaji.pending_len == 0) {
        f->state = FEP_IDLE;
    }
}

void fep_init(fep *f, const fep_dict *dict)
{
    memset(f, 0, sizeof *f);
    f->dict = dict;
    f->state = FEP_OFF;
    f->ascii_mode = false;
    reset_composition(f);
}

void fep_view_get(const fep *f, fep_view *view)
{
    view->state = f->state;
    view->ascii_mode = f->ascii_mode;
    view->input = f->input;
    view->input_len = f->input_len;
    view->convert_len = f->convert_len;
    view->lookahead_len = f->lookahead_len;
    view->span_first = f->span_first;
    view->span_second = f->span_second;
    view->prefer_okurigana = f->prefer_okurigana;
    view->candidate = f->candidate;
    view->candidate_len = f->candidate_len;
    view->candidates = (const fep_char(*)[FEP_CANDIDATE_MAX_CHARS])f->candidates;
    view->candidate_lengths = f->candidate_lengths;
    view->candidate_count = f->candidate_count;
    view->candidate_index = f->candidate_index;
    view->romaji_pending = romaji_pending(&f->romaji);
}

void fep_handle_key(fep *f, fep_key key, fep_result *out)
{
    out->committed_len = 0;

    if (key.type == FEP_KEY_TOGGLE) {
        if (f->state == FEP_OFF) {
            f->state = FEP_IDLE;
        } else {
            reset_composition(f);
            f->state = FEP_OFF;
        }
        return;
    }

    if (key.type == FEP_KEY_ASCII_TOGGLE) {
        if (f->state != FEP_OFF) {
            f->ascii_mode = !f->ascii_mode;
            if (f->input_len > 0) {
                f->state = FEP_INPUT;
            }
        }
        return;
    }

    if (f->ascii_mode && f->state != FEP_OFF) {
        fep_char space = ' ';

        switch (key.type) {
        case FEP_KEY_CHAR:
            feed_char(f, key.ch);
            return;
        case FEP_KEY_SPACE:
            input_append(f, &space, 1, " ");
            f->state = FEP_INPUT;
            return;
        case FEP_KEY_ENTER:
            append_committed(out, f->input, f->input_len);
            reset_composition(f);
            f->state = FEP_IDLE;
            return;
        case FEP_KEY_ESC:
            reset_composition(f);
            f->state = FEP_IDLE;
            return;
        case FEP_KEY_BACKSPACE:
            handle_backspace(f);
            return;
        default:
            return;
        }
    }

    if (f->state == FEP_OFF) {
        return;
    }

    if (f->state == FEP_IDLE) {
        if (key.type == FEP_KEY_CHAR) {
            feed_char(f, key.ch);
        }
        return;
    }

    if (f->state == FEP_INPUT) {
        switch (key.type) {
        case FEP_KEY_CHAR:
            feed_char(f, key.ch);
            break;
        case FEP_KEY_SPACE:
            flush_romaji(f);

            /* A trailing ASCII letter means the user is typing an English
             * word; Space is a literal space there. */
            if (f->input_len > 0 && is_literal_ascii(f, f->input_len - 1)) {
                fep_char space = ' ';

                input_append(f, &space, 1, " ");
                break;
            }

            /* Punctuation at the buffer head is committed as-is, so Space can
             * move past 。 and convert the next clause. */
            while (f->input_len > 0 && is_boundary_char(f->input[0])) {
                append_committed(out, f->input, 1);
                memmove(f->input, f->input + 1,
                        (f->input_len - 1) * sizeof(fep_char));
                memmove(f->romaji_text, f->romaji_text + 1,
                        (f->input_len - 1) * sizeof f->romaji_text[0]);
                memmove(f->romaji_text_len, f->romaji_text_len + 1,
                        (f->input_len - 1) * sizeof f->romaji_text_len[0]);
                f->input_len--;
            }

            start_convert(f);
            if (f->state != FEP_CONVERT) {
                /* Unmatched English runs pass straight through. */
                pass_leading_ascii(f, out);
                start_convert(f);
            }
            break;
        case FEP_KEY_ENTER:
            flush_romaji(f);
            append_committed(out, f->input, f->input_len);
            reset_composition(f);
            f->state = FEP_IDLE;
            break;
        case FEP_KEY_ESC:
            reset_composition(f);
            f->state = FEP_IDLE;
            break;
        case FEP_KEY_BACKSPACE:
            handle_backspace(f);
            break;
        default:
            break;
        }
        return;
    }

    if (f->state == FEP_CONVERT) {
        switch (key.type) {
        case FEP_KEY_ENTER:
            commit_conversion(f, out);
            break;
        case FEP_KEY_SPACE:
            next_candidate(f);
            break;
        case FEP_KEY_LEFT:
            shrink_span(f);
            break;
        case FEP_KEY_RIGHT:
            extend_span(f);
            break;
        case FEP_KEY_ESC:
            cancel_conversion(f);
            break;
        default:
            break;
        }
    }
}
