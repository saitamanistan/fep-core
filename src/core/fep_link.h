#ifndef FEP_LINK_H
#define FEP_LINK_H

#include <stdbool.h>
#include <stdint.h>

/* Target wire format for the FEPCORE <-> FEPIN split.
 *
 * This header is a design anchor, not yet used by the PoC. In DOS, FEPIN will
 * point ES:DI at a fep_exchange block and invoke FEPCORE through a software
 * interrupt multiplex (INT 2Fh is the first candidate). The block contains no
 * pointers, so it is safe across real-mode segments.
 *
 * Wire text is uint16_t code units:
 *   - DOS build: Shift-JIS code unit (ASCII in the low byte).
 *   - PoC adapter: convert from the core's fep_char (uint32_t) at the boundary.
 */

#define FEP_WIRE_MAX_TEXT 64
#define FEP_WIRE_MAX_CANDIDATE 32

/* Stable logical key codes. Append new values; do not renumber. */
typedef enum {
    FEP_LKEY_NONE = 0x0000,
    FEP_LKEY_CHAR = 0x0001,
    FEP_LKEY_SPACE = 0x0002,
    FEP_LKEY_ENTER = 0x0003,
    FEP_LKEY_ESC = 0x0004,
    FEP_LKEY_BACKSPACE = 0x0005,
    FEP_LKEY_DELETE = 0x0006,
    FEP_LKEY_LEFT = 0x0007,
    FEP_LKEY_RIGHT = 0x0008,
    FEP_LKEY_UP = 0x0009,
    FEP_LKEY_DOWN = 0x000A,
    FEP_LKEY_HOME = 0x000B,
    FEP_LKEY_END = 0x000C,
    FEP_LKEY_TOGGLE = 0x0010,
    FEP_LKEY_F6 = 0x0011,
    FEP_LKEY_F7 = 0x0012,
    FEP_LKEY_F8 = 0x0013,
    FEP_LKEY_F9 = 0x0014,
    FEP_LKEY_F10 = 0x0015,
    FEP_LKEY_CONVERT = 0x0020,
    FEP_LKEY_NOCONVERT = 0x0021,
    FEP_LKEY_CANCEL = 0x0022
} fep_logical_key;

typedef enum {
    FEP_CMD_INIT = 1,
    FEP_CMD_KEY = 2,
    FEP_CMD_QUERY = 3,
    FEP_CMD_RESET = 4,
    FEP_CMD_SHUTDOWN = 5
} fep_command;

typedef enum {
    FEP_STATUS_OK = 0,
    FEP_STATUS_BUSY = 1,
    FEP_STATUS_NOT_READY = 2,
    FEP_STATUS_BAD_REQUEST = 3
} fep_status;

typedef struct {
    uint16_t size;    /* sizeof(fep_request), for version checks */
    uint16_t command; /* fep_command */
    uint16_t key;     /* fep_logical_key */
    uint16_t ch;      /* character payload for FEP_LKEY_CHAR */
    uint16_t flags;
} fep_request;

typedef struct {
    uint16_t size; /* sizeof(fep_response) */
    uint16_t status;
    uint16_t state; /* maps to fep_state */
    uint16_t input_len;
    uint16_t convert_len;
    uint16_t lookahead_len;
    uint16_t candidate_len;
    uint16_t committed_len;
    uint16_t input[FEP_WIRE_MAX_TEXT];
    uint16_t candidate[FEP_WIRE_MAX_CANDIDATE];
    uint16_t committed[FEP_WIRE_MAX_TEXT];
} fep_response;

typedef struct {
    fep_request request;
    fep_response response;
} fep_exchange;

/* PoC transport: direct call. A DOS link will implement the same shape over
 * INT 2Fh (or a reserved software interrupt). */
typedef bool (*fep_link_request_fn)(void *ctx, fep_exchange *exchange);

typedef struct {
    fep_link_request_fn request;
    void *ctx;
} fep_link;

#endif /* FEP_LINK_H */
