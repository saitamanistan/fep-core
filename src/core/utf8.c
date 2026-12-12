#include "core/utf8.h"

size_t fep_utf8_decode(const uint8_t *s, size_t nbytes, fep_char *out)
{
    uint8_t b0;
    size_t len;
    size_t i;
    fep_char cp;

    if (nbytes == 0) {
        *out = FEP_CHAR_REPLACEMENT;
        return 0;
    }

    b0 = s[0];
    if (b0 < 0x80) {
        *out = b0;
        return 1;
    }

    if ((b0 & 0xE0) == 0xC0) {
        len = 2;
        cp = b0 & 0x1F;
    } else if ((b0 & 0xF0) == 0xE0) {
        len = 3;
        cp = b0 & 0x0F;
    } else if ((b0 & 0xF8) == 0xF0) {
        len = 4;
        cp = b0 & 0x07;
    } else {
        *out = FEP_CHAR_REPLACEMENT;
        return 1;
    }

    if (len > nbytes) {
        *out = FEP_CHAR_REPLACEMENT;
        return nbytes;
    }

    for (i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            *out = FEP_CHAR_REPLACEMENT;
            return 1;
        }
        cp = (cp << 6) | (s[i] & 0x3F);
    }

    /* Reject overlong forms, surrogates, and out-of-range values. */
    if (cp > FEP_CHAR_MAX || (cp >= 0xD800 && cp <= 0xDFFF) ||
        (len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) ||
        (len == 4 && cp < 0x10000)) {
        *out = FEP_CHAR_REPLACEMENT;
        return 1;
    }

    *out = cp;
    return len;
}

size_t fep_utf8_encode(fep_char c, uint8_t *out, size_t cap)
{
    if (c > FEP_CHAR_MAX || (c >= 0xD800 && c <= 0xDFFF)) {
        c = FEP_CHAR_REPLACEMENT;
    }

    if (c < 0x80) {
        if (cap < 1) {
            return 0;
        }
        out[0] = (uint8_t)c;
        return 1;
    }
    if (c < 0x800) {
        if (cap < 2) {
            return 0;
        }
        out[0] = (uint8_t)(0xC0 | (c >> 6));
        out[1] = (uint8_t)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000) {
        if (cap < 3) {
            return 0;
        }
        out[0] = (uint8_t)(0xE0 | (c >> 12));
        out[1] = (uint8_t)(0x80 | ((c >> 6) & 0x3F));
        out[2] = (uint8_t)(0x80 | (c & 0x3F));
        return 3;
    }
    if (cap < 4) {
        return 0;
    }
    out[0] = (uint8_t)(0xF0 | (c >> 18));
    out[1] = (uint8_t)(0x80 | ((c >> 12) & 0x3F));
    out[2] = (uint8_t)(0x80 | ((c >> 6) & 0x3F));
    out[3] = (uint8_t)(0x80 | (c & 0x3F));
    return 4;
}

size_t fep_utf8_to_chars(const uint8_t *s, size_t nbytes, fep_char *out,
                         size_t cap)
{
    size_t i = 0;
    size_t count = 0;

    while (i < nbytes && count < cap) {
        size_t len = fep_utf8_decode(s + i, nbytes - i, &out[count]);
        if (len == 0) {
            break;
        }
        i += len;
        count++;
    }
    return count;
}

size_t fep_utf8_count(const uint8_t *s, size_t nbytes)
{
    size_t i = 0;
    size_t count = 0;

    while (i < nbytes) {
        fep_char c;
        size_t len = fep_utf8_decode(s + i, nbytes - i, &c);
        if (len == 0) {
            break;
        }
        i += len;
        count++;
    }
    return count;
}

const uint8_t *fep_utf8_next(const uint8_t *s, const uint8_t *end)
{
    fep_char c;
    size_t len;

    if (s >= end) {
        return end;
    }
    len = fep_utf8_decode(s, (size_t)(end - s), &c);
    if (len == 0 || s + len > end) {
        return end;
    }
    return s + len;
}

const uint8_t *fep_utf8_prev(const uint8_t *begin, const uint8_t *cur)
{
    const uint8_t *p;

    if (cur <= begin) {
        return begin;
    }
    p = cur - 1;
    while (p > begin && (*p & 0xC0) == 0x80) {
        p--;
    }
    return p;
}
