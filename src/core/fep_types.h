#ifndef FEP_TYPES_H
#define FEP_TYPES_H

#include <stdint.h>

/* PoC representation: one Unicode scalar value per buffer slot.
 * The DOS build can swap this for a narrower Shift-JIS code unit later. */
typedef uint32_t fep_char;

#define FEP_CHAR_MAX 0x10FFFFu
#define FEP_CHAR_REPLACEMENT 0xFFFDu

/* Maximum unconverted input, in characters. */
#define FEP_INPUT_MAX_CHARS 64

#endif /* FEP_TYPES_H */
