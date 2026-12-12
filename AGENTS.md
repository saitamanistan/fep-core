# AGENTS.md

## Current focus
- Build a **pure C** FEP core. Ignore DOS, TSR, interrupts, VRAM, and Shift-JIS for now; keep everything host-testable.
- PoC encoding: `fep_char` is a `uint32_t` Unicode scalar value internally; UTF-8 is used only at the host I/O boundary.
- Branch `master`, no commits yet.

## Target architecture (design only, not implemented)
- Two TSRs: **FEPCORE** (engine; no keyboard/display hooks) and **FEPIN** (INT 16h/18h hook, logical-key mapping, line-25 display).
- FEPIN calls FEPCORE through a software-interrupt request/response block; FEPCORE returns committed text plus a status model.
- Dictionary body stays on disk; FEPCORE keeps only indexes. See `docs/ARCHITECTURE.md` and `src/core/fep_link.h`.
- The PoC demo simulates this split with a direct call to `fep_handle_key`. The front end only sees `fep_result` (committed text) and `fep_view` (state, preedit, candidates); it must not read the engine struct. Romaji->kana and the keystroke history live in the engine so mixed English input can be reconstructed.

## Commands (verified)
- The Windows host has no C toolchain. Use WSL2 Ubuntu: `gcc 13.3.0`, GNU Make 4.3. CMake and clang are not installed.
- WSL path to this repo: `/mnt/c/Users/kazuh/vscode/fep-core`.
- Build and test:
  `wsl -e bash -lc 'cd /mnt/c/Users/kazuh/vscode/fep-core && make setup build test'`
- Targets: `setup` (toolchain check, build dirs, and dictionary preparation), `build` (static core library), `test` (all unit tests), `demo` (host console demo), `dict` (download/merge/index SKK dictionaries), `clean`, `all` (build + test).
- `make setup` downloads `SKK-JISYO.L` and `SKK-JISYO.edict` on first run (~5 MB) and writes `dict/SKK-JISYO.all.{utf8,idx}`. `dict/` is git-ignored; a fresh clone needs one networked `make setup`.
- `make test` runs every test; there is no single-test filter yet.
- Host demo (run inside WSL): `make demo`. `FEP_DEMO_DEBUG=1` prints the two-bunsetsu span and matching dictionary entry; `FEP_DEMO_PLAIN=1` keeps output line-oriented for pipes. `Ctrl-T` toggles, `Ctrl-C` quits.
- The demo TUI uses **ncursesw** (`libncurses-dev`, installed in WSL via `wsl -u root apt-get install -y libncurses-dev`). Link flags come from `pkg-config --libs ncursesw`. Only `src/hal/screen.c` includes curses; the core has no curses dependency. Wide-char API needs `_XOPEN_SOURCE_EXTENDED` in that file.
- The TUI shows the document area, the status bar, and an internal panel (state, span, okurigana flag, candidate list, kana/romaji buffers).
- Session recording/replay: `FEP_RECORD=file` saves each key (and committed text) as a test fixture; `FEP_REPLAY=file` replays and exits nonzero on a mismatch. See `docs/TESTING.md`. Committed fixtures (`tests/data/session_*.txt`) must be recorded with the demo dictionary, since `dict/` is git-ignored.

## Core rules
- C99 + `stdint.h`; never assume `int` width.
- No `malloc`/`free`/`realloc`; use static, fixed-size arrays only.
- Core is a pure state machine: `(state, key event) -> (next state, committed chars, status-line model)`.
- No OS/platform calls in core. Host I/O goes through a thin adapter; keep it replaceable.
- All positions and lengths are character counts, not bytes.
- States: `OFF`, `IDLE`, `INPUT`, `CONVERT`, `CANDIDATE`.
- Existing modules: `fep_types.h` (`fep_char`), `utf8.*` (UTF-8 <-> code points), `romaji.*` (romaji -> kana, including っ and ん), `dict.h` (lookup interface), `convert.*` (two-bunsetsu lookahead), `fep.*` (state machine).
- `romaji_feed` expects lowercase `a`-`z`. Uppercase/literal handling belongs to the state machine, not the romaji table.
- Conversion start: take the longest single dictionary key (`longest_exact`) and the longest "word + particle" split. The split wins when it reaches farther, or ties while the single key has only one candidate (`きょう+は -> 今日は`); a word with alternatives keeps dictionary order (`たなか -> 田中`). A lone particle is left as kana.
- Candidate order: composition (content word + particle surface) first when the exact entry has a single candidate, otherwise dictionary order. `Space` cycles the candidate list.
- `Enter` in CONVERT commits the current span and automatically starts converting the remaining input; if the remainder is a particle it stays as kana (state INPUT).
- `<-`/`->` in CONVERT shrink/extend the span by one character and re-search.
- The PoC state machine handles letters, Space (start/next candidate), Enter (commit/advance), Esc, Backspace, Left/Right (span resize), and toggle. F6-F10 and cursor editing are deferred.
- Okurigana: the last kana is mapped to its consonant (`かく -> かk`), looked up, and the dropped kana is appended (`書` -> `書く`). A shorter okurigana span is preferred when a lone long entry hides a verb+suffix split (`かきます -> 書き + ます`). `ます`/`です`/`ました`/`ません`/`でした` prefixes stay as kana.
- Editing is state-dependent: in INPUT, `<-`/`->` move the cursor and Backspace/Delete edit around it; in CONVERT, `<-`/`->` resize the span. The PoC currently implements end-only Backspace; the target map is `docs/KEY_BINDINGS.md`.
- Dictionary access is abstracted by `fep_dict` in `dict.h`; tests use a mock. The real disk-backed adapter and okurigana lookup are not implemented yet.
- Dictionary body is **not resident**. Only the first-byte index and block index may stay in memory; a lookup reads one block from disk into a transient buffer and discards it. The test mock is a test double, not a loader.

## Layout
- `src/core/` - portable core; add new core modules here.
- `src/hal/` - host adapters: `term.*` (thin POSIX termios/ANSI wrapper), `demo.*`, `demo_dict.*` (demo-only in-memory dictionary). No ncurses/GTK dependency.
- `tests/` - small assert-based harness (`test.h`, `test_runner.c`, per-module tests).
- `tools/` - offline build tools (currently `build_dict.py`); not part of `make test`.
- `build/` - generated and git-ignored.

## Test data
- Prefer table-driven cases shaped as `{keystrokes, expected UTF-8 or code points}`.
- Japanese-sentence corpora are useful as round-trip tests, but only for a canonical, unambiguous transliteration: hiragana only, `し -> shi`, `ち -> chi`, `つ -> tsu`, `ん -> nn`, and small kana via `x...` (`っ -> xtu`, `ゃ -> xya`).
- Keep ambiguous spellings (`si`/`shi`, `ti`/`chi`, ...) as explicit cases, not generated ones.
- Kanji needs readings; do not try to derive keystrokes directly from kanji sentences.
- Generate fixtures offline and commit them; do not make the test run depend on a generator.

## Dictionary (later)
- Source: https://github.com/tats/skkdic (`SKK-JISYO.M`): EUC-JP, 144,468 bytes, GPLv2+. Not vendored; decode to UTF-8 for offline tooling and do not commit the full dictionary.
- Storage plan: the dictionary body stays on disk. Only the first-byte index (256 x 4 B) and block index are resident; a lookup reads one block into a transient buffer and discards it. No resident block cache in conventional memory for the PoC, and no single-stream compression (it breaks binary search).
- Prototype: `tools/build_dict.py <SKK-JISYO.M-or-URL> build/SKK-JISYO.M.fepd` emits 1-byte kana keys, front-coded blocks split at first-byte boundaries, a 256-entry first-byte index, and a block index. Measured 94,724 bytes for M (65.6% of the 144,468-byte source), 210 blocks; round-trip and indexed lookup verified. No full scan. Not wired into the C core yet. See `docs/DICTIONARY.md`.
- Tests use small UTF-8 fixtures for now. Shift-JIS preprocessing belongs to the DOS phase.

## Future / out of scope now
- DOS/x86 will use OpenWatcom; keep its constraints out of the portable core.
- Shift-JIS, INT 16h/18h, INT 10h, VRAM, and TSR packaging are later phases.
- PoC ignores XMS/EMS/UMB. In the DOS implementation, move static tables (romaji table, dictionary indexes, etc.) out of conventional memory and keep only the working set resident.
- Design material goes under `docs/` (see `docs/DICTIONARY.md`, `docs/KEY_BINDINGS.md`, `docs/ARCHITECTURE.md`, `docs/TESTING.md`).
