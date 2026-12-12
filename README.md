# fep-core

A portable Japanese front-end processor (FEP) core, written in C99, plus a
host-side console demo. The target is a TSR-based FEP for FreeDOS/DOS/V and
PC-98; this repository currently contains the machine-independent core and a
Linux/WSL harness.

## Status

Proof of concept. The Japanese input pipeline works end to end on the host:

- romaji to hiragana (including `っ` and `ん`)
- two-bunsetsu lookahead with particle boundaries
- okurigana lookup, including sound changes (`へって` -> `減って`)
- grammar table for particles and auxiliaries (case/topic/final, ren'yō/mizen)
- candidate list: dictionary first, then kana / katakana / ASCII variants
- punctuation terminates a conversion span
- SKK dictionary on disk, searched through a separate block index
- session record/replay for tests
- ncurses demo with a document pane, candidate pane, and internal-state pane

Not implemented yet: cursor editing, F6-F10 character-type conversion,
candidate paging/number selection, multi-kana okurigana (`食べる`), and the
DOS TSR layers (INT 16h/18h hooks, VRAM, Shift-JIS conversion).

## Requirements

- gcc and GNU make (tested with gcc 13, make 4.3 under WSL2 Ubuntu)
- python3 (dictionary tooling)
- curl (first-time dictionary download)
- libncurses-dev (demo only)

## Build and run

```bash
make setup      # toolchain check, build dirs, dictionary download/merge/index
make build
make test
make demo
```

`make setup` downloads `SKK-JISYO.L` and `SKK-JISYO.edict` from
[skk-dev/dict](https://github.com/skk-dev/dict) on first run (about 5 MB) and
writes `dict/SKK-JISYO.all.{utf8,idx}`. `dict/` is git-ignored, so a fresh
clone needs one networked `make setup`. Use `make dict` to rebuild only the
dictionaries.

If the dictionaries are missing, `make demo` falls back to a small built-in
demo dictionary.

## Demo controls

| Key | Action |
|---|---|
| `Ctrl-T` | FEP on/off |
| `a`-`z` | romaji input |
| `Space` | convert / next candidate |
| `Enter` | commit, then convert the next bunsetsu |
| `Left` / `Right` | shrink / extend the conversion span |
| `Esc` | cancel conversion |
| `Backspace` | delete |
| `Ctrl-E` | ASCII mode (English input) |
| `Ctrl-C` | quit |

`FEP_DEMO_DEBUG=1` prints lookup details. `FEP_DEMO_PLAIN=1` keeps output
line-oriented for pipes. `FEP_RECORD=file` records a session; `FEP_REPLAY=file`
replays it and exits non-zero on a mismatch.

## Layout

```
src/core/   portable core (no OS calls, no malloc)
  fep.*       input state machine, preedit, candidates
  romaji.*    romaji -> kana table and pending buffer
  convert.*   two-bunsetsu lookahead
  grammar.*   particles, auxiliaries, kana-preferred words
  dict.h      dictionary lookup interface
  utf8.*      UTF-8 <-> code points
src/hal/    host adapters
  demo.*      console demo (plays the FEPIN role)
  skk_dict.*  disk-backed SKK dictionary (index resident, data seeked)
  screen.*    ncurses wrapper
  term.*      plain terminal input
  session.*   record/replay format
tests/      assert-based unit tests and fixtures
tools/      prepare_skk.py, merge_skk.py, build_skk_index.py, build_dict.py
docs/       architecture, dictionary format, key bindings, testing
```

## Design notes

- **No dynamic memory.** Fixed arrays sized for conventional-memory limits.
- **Core / front-end split.** The engine owns keystrokes, romaji state, the
  preedit, and candidates. The front end only renders `fep_view` and injects
  committed text. The target DOS design uses two TSRs (engine and input/display)
  communicating through a software interrupt; see `docs/ARCHITECTURE.md`.
- **Dictionary on disk.** Only a first-byte index and a block index stay in
  memory; one block is read per lookup. `docs/DICTIONARY.md` describes the
  format and measurements.
- **Keystrokes are kept.** Each input character records the keystrokes that
  produced it, so ASCII candidates can be reconstructed.
- **Encoding.** The core uses `uint32_t` code points; UTF-8 is used at the host
  boundary. Shift-JIS belongs to the DOS layer.

## Dictionaries and licensing

The SKK dictionaries are not vendored. `SKK-JISYO.L` is distributed under the
GPLv2+ by the SKK Development Team; `SKK-JISYO.edict` is derived from EDICT and
carries its own license. Check both before redistributing generated data.

## Documentation

- `docs/ARCHITECTURE.md` - two-TSR design, wire format, engine/front-end split
- `docs/DICTIONARY.md` - compact format prototype and the runtime index
- `docs/KEY_BINDINGS.md` - editing and conversion key map
- `docs/TESTING.md` - session recording and test workflow
