# Compact dictionary format (prototype)

Source dictionary: [`SKK-JISYO.M`](https://github.com/tats/skkdic) (EUC-JP, GPLv2+).
It is not vendored. The build tool is `tools/build_dict.py`; output goes to
`build/` and is git-ignored.

## Goals

- Keep keys seekable: no single-stream compression.
- Store readings as 1-byte kana codes.
- Compress keys with front coding inside small, independently addressable blocks.
- Keep a first-byte index and a fixed-size block index in memory; read one block per lookup.
- Never keep the dictionary body resident in memory.

## Layout (little-endian)

```
header (32 bytes)
  magic[4] = "FEPD"
  u8  version
  u8  flags
  u16 block_entries
  u16 entry_count
  u16 block_count
  u32 index_offset          # start of the first-byte index
  u32 block_index_offset    # start of the block index
  u32 data_offset
  u32 file_size
  u8  reserved[4]

first-byte index (256 * 4 bytes)
  u16 first_block
  u16 block_count

block index (block_count * 24 bytes)
  u8  key_len
  u8  key[15]          # full first key of the block, zero padded
  u32 block_offset
  u16 entry_count
  u16 reserved

block data
  u8  entry_count
  repeated:
    u8  prefix_suffix  # high nibble prefix_len, low nibble suffix_len
    u8  suffix[suffix_len]
    u8  candidate_count
    repeated:
      u8  candidate_len
      u8  candidate[candidate_len]   # Shift-JIS
```

`prefix_len` is the shared prefix with the previous key in the same block.
The first entry of a block has `prefix_len = 0` and repeats the key stored in
the index. Blocks never cross a first-byte boundary, so the first-byte index
maps directly to a contiguous run of blocks.

## Key encoding

- ASCII `U+0000..U+007F` -> the same byte.
- Hiragana `U+3041..U+3096` -> `0x80 + (cp - 0x3041)`.
- `U+30FC` (`ー`) -> `0xD6`.
- Other code points are rejected by the builder.

The current M dictionary needs no other characters (5 keys contain `ー`).

## Measurements for SKK-JISYO.M

| item | value |
|---|---:|
| source (EUC-JP) | 144,468 B |
| entries | 8,346 |
| blocks (up to 64 entries) | 210 |
| key bytes (1-byte kana) | 32,657 B |
| first-byte index | 1,024 B |
| block index | 5,040 B |
| block data | 88,628 B |
| output | 94,724 B (65.6%) |
| max key length | 14 |
| max candidate length | 26 B (Shift-JIS) |
| skipped candidates | 0 |

A round-trip read of the generated file reconstructs all 8,346 entries and
matches the parsed source. Indexed lookups through the first-byte and block
indexes also match the source candidates.

## Lookup

1. Encode the reading to 1-byte key form.
2. `first_index[key[0]]` gives `(first_block, block_count)`. A count of 0 is a
   miss without touching the data area.
3. Binary search the block index inside that range for the last block whose
   first key is `<= target`.
4. Read that block into a transient buffer, decode the front-coded keys, and
   scan up to 64 entries. Discard the buffer after the lookup; do not keep a
   resident dictionary block cache.

No full-dictionary scan is needed, and no dictionary body is resident.

## Not implemented yet

- DOS memory placement (XMS/EMS/UMB) for the indexes and other tables. The PoC
  keeps them in host memory and deliberately ignores this.
- Block compression (for example LZSS per block) if size becomes critical.
- Okurigana with more than one trailing kana (`食べる`, `たb` + べる). Only
  single-kana okurigana (`書く`, `読む`) is reconstructed.

## Runtime adapter (PoC)

The `.fepd` packed format above is a prototype. The running demo uses a simpler
pair instead: sorted UTF-8 data plus a separate index file.

- Data: sorted UTF-8 SKK text from `tools/prepare_skk.py` (L: 6,154,299 bytes).
- Index: `tools/build_skk_index.py` writes a separate `.idx` file
  (L: 58,976 bytes at 128 lines/block).
- `src/hal/skk_dict.*` keeps only the index resident, `fseek`s the data file and
  reads one block per lookup. Keys longer than 31 bytes are stored as prefix
  hints, so lookup scans forward from the binary-search position.
- Demo: `FEP_DICT=<data>:<index> ./build/bin/fep_demo`. Dictionary files live in
  `dict/` (git-ignored); regenerate with
  `tools/prepare_skk.py` then `tools/build_skk_index.py --block-lines 128`.
