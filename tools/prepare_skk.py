#!/usr/bin/env python3
"""Prepare an SKK dictionary for byte-order binary search.

Reads an EUC-JP SKK file, drops comment lines, and writes sorted UTF-8.
Run `tools/build_skk_index.py` on the output to produce the separate index.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path, help="SKK-JISYO.* (EUC-JP)")
    parser.add_argument("output", type=Path, help="sorted UTF-8 output")
    args = parser.parse_args()

    raw = args.source.read_bytes()
    entries = []

    for line in raw.decode("euc_jp", "ignore").splitlines():
        if not line or line.startswith(";;"):
            continue
        if " " not in line:
            continue
        key, rest = line.split(" ", 1)
        if not rest.startswith("/"):
            continue
        entries.append((key.encode("utf-8"), line))

    entries.sort(key=lambda item: item[0])

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as out:
        out.write(";; sorted UTF-8 for FEP byte-order search\n")
        for _key, line in entries:
            out.write(line)
            out.write("\n")

    print(f"source : {len(raw)} bytes")
    print(f"entries: {len(entries)}")
    print(f"output : {args.output} ({args.output.stat().st_size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
