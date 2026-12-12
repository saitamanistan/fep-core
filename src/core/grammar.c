#include "core/grammar.h"

#include <string.h>

typedef struct {
    fep_char text[4];
    size_t len;
    fep_attach kind;
} aux_entry;

#define AUX(...)                                                              \
    {                                                                         \
        {__VA_ARGS__},                                                        \
    }

/* Readings, not surfaces. ました/ません/でした are listed before ます/です so
 * the longest match wins. */
static const aux_entry AUXILIARIES[] = {
    {{0x307E, 0x3057, 0x305F}, 3, FEP_ATTACH_RENYOU},  /* ました */
    {{0x307E, 0x305B, 0x3093}, 3, FEP_ATTACH_RENYOU},  /* ません */
    {{0x3067, 0x3057, 0x305F}, 3, FEP_ATTACH_TAIGEN},  /* でした */
    {{0x3067, 0x3057, 0x3087, 0x3046}, 4, FEP_ATTACH_SHUSHI}, /* でしょう */
    {{0x307E, 0x3059}, 2, FEP_ATTACH_RENYOU},          /* ます */
    {{0x3067, 0x3059}, 2, FEP_ATTACH_TAIGEN},          /* です */
    {{0x3060}, 1, FEP_ATTACH_TAIGEN},                  /* だ */
    {{0x3067}, 1, FEP_ATTACH_RENYOU},                  /* で */
    {{0x305F}, 1, FEP_ATTACH_RENYOU},                  /* た */
    {{0x3066}, 1, FEP_ATTACH_RENYOU},                  /* て */
    {{0x305F, 0x3044}, 2, FEP_ATTACH_RENYOU},          /* たい */
    {{0x305F, 0x304F}, 2, FEP_ATTACH_RENYOU},          /* たく */
    {{0x305F, 0x304B, 0x3063, 0x305F}, 4, FEP_ATTACH_RENYOU}, /* たかった */
    {{0x306A, 0x3044}, 2, FEP_ATTACH_MIZEN},           /* ない */
    {{0x306A, 0x304F}, 2, FEP_ATTACH_MIZEN},           /* なく */
    {{0x306A, 0x304B, 0x3063, 0x305F}, 4, FEP_ATTACH_MIZEN}, /* なかった */
};

/* Words conventionally written in kana. They get kana as candidate 1. */
static const struct {
    fep_char text[4];
    size_t len;
} KANA_WORDS[] = {
    {{0x305F, 0x3044}, 2},                    /* たい */
    {{0x305F, 0x304F}, 2},                    /* たく */
    {{0x305F, 0x304B, 0x3063, 0x305F}, 4},    /* たかった */
    {{0x306A, 0x3044}, 2},                    /* ない */
    {{0x306A, 0x304F}, 2},                    /* なく */
    {{0x306A, 0x304B, 0x3063, 0x305F}, 4},    /* なかった */
    {{0x3067, 0x3057, 0x3087, 0x3046}, 4},    /* でしょう */
};

fep_particle_kind grammar_particle_kind(fep_char c)
{
    switch (c) {
    case 0x304C: /* が */
    case 0x3092: /* を */
    case 0x306B: /* に */
    case 0x3067: /* で */
    case 0x3068: /* と */
    case 0x3078: /* へ */
    case 0x306E: /* の */
        return FEP_PARTICLE_CASE;
    case 0x306F: /* は */
    case 0x3082: /* も */
        return FEP_PARTICLE_TOPIC;
    case 0x304B: /* か */
    case 0x306D: /* ね */
    case 0x3088: /* よ */
    case 0x306A: /* な */
        return FEP_PARTICLE_FINAL;
    default:
        return FEP_PARTICLE_NONE;
    }
}

bool grammar_is_particle(fep_char c)
{
    return grammar_particle_kind(c) != FEP_PARTICLE_NONE;
}

bool grammar_particle_attaches(fep_char c)
{
    fep_particle_kind kind = grammar_particle_kind(c);

    return kind == FEP_PARTICLE_CASE || kind == FEP_PARTICLE_TOPIC;
}

size_t grammar_auxiliary(const fep_char *reading, size_t len,
                         fep_attach *kind)
{
    size_t i;

    for (i = 0; i < sizeof AUXILIARIES / sizeof AUXILIARIES[0]; i++) {
        const aux_entry *entry = &AUXILIARIES[i];

        if (len >= entry->len &&
            memcmp(reading, entry->text,
                   entry->len * sizeof(fep_char)) == 0) {
            if (kind != NULL) {
                *kind = entry->kind;
            }
            return entry->len;
        }
    }
    return 0;
}

size_t grammar_kana_word(const fep_char *reading, size_t len)
{
    size_t i;

    for (i = 0; i < sizeof KANA_WORDS / sizeof KANA_WORDS[0]; i++) {
        if (len >= KANA_WORDS[i].len &&
            memcmp(reading, KANA_WORDS[i].text,
                   KANA_WORDS[i].len * sizeof(fep_char)) == 0) {
            return KANA_WORDS[i].len;
        }
    }
    return 0;
}
