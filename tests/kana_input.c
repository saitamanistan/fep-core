#include "kana_input.h"

#include <string.h>

#include "core/fep_types.h"
#include "core/utf8.h"

typedef struct {
    fep_char kana;
    const char *romaji;
} kana_entry;

/* Canonical, unambiguous spellings. Small kana use x-variants and ん uses
 * "nn" so the mapping can be applied character by character. */
static const kana_entry KANA_TABLE[] = {
    {0x3042, "a"},   {0x3044, "i"},   {0x3046, "u"},   {0x3048, "e"},
    {0x304A, "o"},

    {0x304B, "ka"},  {0x304D, "ki"},  {0x304F, "ku"},  {0x3051, "ke"},
    {0x3053, "ko"},  {0x304C, "ga"},  {0x304E, "gi"},  {0x3050, "gu"},
    {0x3052, "ge"},  {0x3054, "go"},

    {0x3055, "sa"},  {0x3057, "shi"}, {0x3059, "su"},  {0x305B, "se"},
    {0x305D, "so"},  {0x3056, "za"},  {0x3058, "ji"},  {0x305A, "zu"},
    {0x305C, "ze"},  {0x305E, "zo"},

    {0x305F, "ta"},  {0x3061, "chi"}, {0x3064, "tsu"}, {0x3066, "te"},
    {0x3068, "to"},  {0x3060, "da"},  {0x3062, "di"},  {0x3065, "du"},
    {0x3067, "de"},  {0x3069, "do"},

    {0x306A, "na"},  {0x306B, "ni"},  {0x306C, "nu"},  {0x306D, "ne"},
    {0x306E, "no"},

    {0x306F, "ha"},  {0x3072, "hi"},  {0x3075, "fu"},  {0x3078, "he"},
    {0x307B, "ho"},  {0x3070, "ba"},  {0x3073, "bi"},  {0x3076, "bu"},
    {0x3079, "be"},  {0x307C, "bo"},  {0x3071, "pa"},  {0x3074, "pi"},
    {0x3077, "pu"},  {0x307A, "pe"},  {0x307D, "po"},

    {0x307E, "ma"},  {0x307F, "mi"},  {0x3080, "mu"},  {0x3081, "me"},
    {0x3082, "mo"},

    {0x3084, "ya"},  {0x3086, "yu"},  {0x3088, "yo"},

    {0x3089, "ra"},  {0x308A, "ri"},  {0x308B, "ru"},  {0x308C, "re"},
    {0x308D, "ro"},

    {0x308F, "wa"},  {0x3092, "wo"},  {0x3093, "nn"},  {0x3094, "vu"},

    {0x3041, "xa"},  {0x3043, "xi"},  {0x3045, "xu"},  {0x3047, "xe"},
    {0x3049, "xo"},  {0x3083, "xya"}, {0x3085, "xyu"}, {0x3087, "xyo"},
    {0x3063, "xtu"}, {0x308E, "xwa"},
};

size_t kana_to_romaji(const char *kana, char *out, size_t cap)
{
    const uint8_t *p = (const uint8_t *)kana;
    size_t remaining = strlen(kana);
    size_t n = 0;

    while (remaining > 0) {
        fep_char cp;
        const char *romaji = NULL;
        size_t len = fep_utf8_decode(p, remaining, &cp);
        size_t i;

        for (i = 0; i < sizeof KANA_TABLE / sizeof KANA_TABLE[0]; i++) {
            if (KANA_TABLE[i].kana == cp) {
                romaji = KANA_TABLE[i].romaji;
                break;
            }
        }
        if (romaji == NULL) {
            return 0;
        }

        {
            size_t romaji_len = strlen(romaji);
            if (n + romaji_len + 1 > cap) {
                return 0;
            }
            memcpy(out + n, romaji, romaji_len);
            n += romaji_len;
        }

        p += len;
        remaining -= len;
    }

    if (n < cap) {
        out[n] = '\0';
    }
    return n;
}
