#ifndef FEP_HAL_SESSION_H
#define FEP_HAL_SESSION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "core/fep.h"

/* Record/replay format (one key per line):
 *
 *   TOGGLE
 *   k
 *   SPACE => 今日
 *   ENTER
 *
 * Key names: a single letter a-z, SPACE, ENTER, ESC, BS, LEFT, RIGHT, TOGGLE.
 * Anything after " => " is the text committed by that key. Lines starting
 * with '#' are comments. This lets a recorded session double as a test. */

/* Returns 1 on a key, 0 at EOF. `expected` is empty when the file has no
 * " => " text for that key. */
int session_next(FILE *file, fep_key *key, char *expected, size_t cap);

/* Writes one key line, appending " => <committed>" when there is output. */
void session_write(FILE *file, fep_key key, const fep_result *result);

#endif /* FEP_HAL_SESSION_H */
