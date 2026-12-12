#!/usr/bin/env python3
"""Build a separate block index for a sorted UTF-8 SKK dictionary.

The data file is not modified. The index is written separately so the runtime
can keep only the index in memory and seek the data file for one block.

Index layout (little-endian):

  header (32 bytes)
    magic[4] = "FEPI"
    u16 version
    u16 header_size
    u16 block_lines
    u16 reserved
    u32 block_count
    u32 entry_count
    u32 data_size
    u32 first_index_size
    u32 block_index_size

  first-byte index (256 * 4 bytes)
    u16 first_block
    u16 block_count

  block index (block_count * 40 bytes)
    u8  key_len
    u8  key[31]          # first key of the block, zero padded
    u32 data_offset
    u16 entry_count
    u16 reserved

Blocks never cross a first-byte boundary, so the first-byte index maps to a
contiguous run of blocks. Keys are compared as raw UTF-8 bytes.

The block key is a **prefix hint**: keys longer than 31 bytes are truncated.
On lookup, binary search with the hint and then scan neighbouring blocks using
the full keys decoded from the data file.
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

MAGIC = b"FEPI"
VERSION = 1
HEADER_SIZE = 32
FIRST_INDEX_ENTRIES = 256
FIRST_INDEX_ENTRY_SIZE = 4
INDEX_KEY_BYTES = 31
BLOCK_ENTRY_SIZE = 40


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("data", type=Path, help="sorted UTF-8 SKK file")
    parser.add_argument("index", type=Path, help="output .idx file")
    parser.add_argument("--block-lines", type=int, default=128)
    args = parser.parse_args()

    if args.block_lines < 1 or args.block_lines > 0xFFFF:
        print("error: --block-lines must be 1..65535", file=sys.stderr)
        return 1

    data = args.data.read_bytes()
    entries = []
    offset = 0
    previous_key = None

    for line in data.splitlines(keepends=True):
        raw = line.rstrip(b"\r\n")
        if raw and not raw.startswith(b";;"):
            space = raw.find(b" ")
            if space > 0:
                key = raw[:space]
                if previous_key is not None and key < previous_key:
                    print(
                        f"error: data is not sorted at offset {offset}: "
                        f"{key!r} < {previous_key!r}",
                        file=sys.stderr,
                    )
                    return 1
                if len(key) > INDEX_KEY_BYTES:
                    key = key[:INDEX_KEY_BYTES]  # prefix hint only
                previous_key = key
                entries.append((key, offset))
        offset += len(line)

    chunks = []
    current = []
    current_first = None
    for entry in entries:
        key = entry[0]
        if current and (
            len(current) >= args.block_lines or key[0] != current_first
        ):
            chunks.append(current)
            current = []
        if not current:
            current_first = key[0]
        current.append(entry)
    if current:
        chunks.append(current)

    if len(chunks) > 0xFFFF:
        print("error: too many blocks for u16 first-byte index", file=sys.stderr)
        return 1

    first_index = [[0, 0] for _ in range(FIRST_INDEX_ENTRIES)]
    for block_number, chunk in enumerate(chunks):
        first_byte = chunk[0][0][0]
        if first_index[first_byte][1] == 0:
            first_index[first_byte] = [block_number, 1]
        else:
            first_index[first_byte][1] += 1

    first_size = FIRST_INDEX_ENTRIES * FIRST_INDEX_ENTRY_SIZE
    block_size = len(chunks) * BLOCK_ENTRY_SIZE

    header = struct.pack(
        "<4sHHHHIIIII",
        MAGIC,
        VERSION,
        HEADER_SIZE,
        args.block_lines,
        0,
        len(chunks),
        len(entries),
        len(data),
        first_size,
        block_size,
    )

    first = bytearray()
    for first_block, block_count in first_index:
        first += struct.pack("<HH", first_block, block_count)

    blocks = bytearray()
    for chunk in chunks:
        key = chunk[0][0]
        offset = chunk[0][1]
        blocks += struct.pack("<B", len(key))
        blocks += key.ljust(INDEX_KEY_BYTES, b"\0")
        blocks += struct.pack("<IHH", offset, len(chunk), 0)

    args.index.parent.mkdir(parents=True, exist_ok=True)
    args.index.write_bytes(header + first + blocks)

    print(f"data        : {len(data)} bytes, {len(entries)} entries")
    print(f"blocks      : {len(chunks)} (<= {args.block_lines} lines)")
    print(f"first index : {first_size} bytes")
    print(f"block index : {block_size} bytes")
    print(f"index       : {len(header) + first_size + block_size} bytes")
    print(f"output      : {args.index}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
