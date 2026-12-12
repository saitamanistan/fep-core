#!/usr/bin/env python3
"""Merge prepared (sorted UTF-8) SKK dictionaries into one file.

Keys are compared as raw bytes; the first entry for a key wins. This lets the
runtime use one index for both kana keys (SKK-JISYO.L) and ASCII keys
(SKK-JISYO.edict).
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    parser.add_argument("inputs", nargs="+", type=Path)
    args = parser.parse_args()

    entries: dict[bytes, str] = {}

    for path in args.inputs:
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line or line.startswith(";;"):
                continue
            space = line.find(" ")
            if space <= 0:
                continue
            key = line[:space].encode("utf-8")
            if key not in entries:
                entries[key] = line

    ordered = [entries[key] for key in sorted(entries)]

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as out:
        out.write(";; merged UTF-8 dictionary\n")
        for line in ordered:
            out.write(line)
            out.write("\n")

    print(f"entries: {len(ordered)}")
    print(f"output : {args.output} ({args.output.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
