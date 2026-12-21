#!/usr/bin/env python3
"""Generate compact metadata for a C byte-array include file."""

from __future__ import annotations

import re
import sys
from pathlib import Path


def parse_bytes(source: Path) -> list[int]:
    text = source.read_text(encoding="utf-8")
    try:
        body = text.split("{", 1)[1].rsplit("}", 1)[0]
    except IndexError as exc:
        raise ValueError(f"{source}: expected a C array initializer") from exc

    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    body = re.sub(r"//.*", "", body)
    values: list[int] = []
    for token in re.findall(r"0[xX][0-9A-Fa-f]+|\b\d+\b", body):
        value = int(token, 0)
        if not 0 <= value <= 0xFF:
            raise ValueError(f"{source}: byte value out of range: {token}")
        values.append(value)
    if not values:
        raise ValueError(f"{source}: no byte values found")
    return values


def find_loop_offset(data: list[int]) -> int:
    """Return the source offset immediately after the first loop-start marker."""
    pos = 0
    while pos < len(data):
        command = data[pos]
        pos += 1
        if command == 0xFF:
            raise ValueError("unsupported future stream command before loop start")
        command_type = command & 0xE0
        if command_type < 0xA0:  # note-on
            pos += 1
        elif command_type == 0xA0:  # program change
            pos += 1
        elif command_type == 0xC0:  # marker or delay
            subtype = command & 0x03
            if subtype == 1:  # loop start; songPos points after this byte
                return pos
            if subtype == 3 and ((command & 0x1C) >> 2) == 7:
                pos += 1
        else:  # controller
            pos += 1
        if pos > len(data):
            raise ValueError("truncated compact music stream")
    raise ValueError("compact music stream has no loop-start marker")


def main() -> int:
    if len(sys.argv) != 3:
        print(f"usage: {Path(sys.argv[0]).name} INPUT.inc OUTPUT.inc", file=sys.stderr)
        return 2

    source = Path(sys.argv[1])
    output = Path(sys.argv[2])
    data = parse_bytes(source)
    byte_count = len(data)
    sector_count = (byte_count + 511) // 512
    loop_offset = find_loop_offset(data)

    content = f"""#ifndef CATACOMBS_MUSIC_DATA_INC
#define CATACOMBS_MUSIC_DATA_INC

#define CATACOMBS_MUSIC_BYTES {byte_count}U
#define CATACOMBS_MUSIC_SECTORS {sector_count}U
#define CATACOMBS_MUSIC_LOOP_OFFSET {loop_offset}U

#endif
"""
    output.parent.mkdir(parents=True, exist_ok=True)
    if not output.exists() or output.read_text(encoding="utf-8") != content:
        output.write_text(content, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
