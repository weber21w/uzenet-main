#!/usr/bin/env python3
"""Generate the EX-only Mode 3 core with its restore list stored in SPI RAM."""

from __future__ import annotations

import argparse
import re
import shutil
from pathlib import Path


def replace_once(text: str, pattern: str, replacement: str, label: str) -> str:
    result, count = re.subn(pattern, replacement, text, count=1, flags=re.MULTILINE)
    if count != 1:
        raise SystemExit(f"could not patch {label}: expected one match, found {count}")
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--kernel", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    source = args.kernel / "videoMode3" / "videoMode3.c"
    engine = args.kernel / "uzeboxVideoEngine.c"
    if not source.is_file() or not engine.is_file():
        raise SystemExit(f"Uzebox kernel sources not found below {args.kernel}")

    output_mode = args.output / "videoMode3"
    output_mode.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(engine, args.output / "uzeboxVideoEngine.c")

    text = source.read_text(encoding="utf-8")
    text = replace_once(
        text,
        r'(#include\s+[<"]uzebox\.h[>"]\s*)',
        r'\1\n#include "mode3Ex/tor_spiram_restore.h"\n',
        "Mode 3 include",
    )
    text = replace_once(
        text,
        (
            r"#if\s*\(\s*RTLIST_ENABLE\s*!=\s*0\s*\)\s*"
            r"ram_tiles_restore\s*\[\s*free_tile_index\s*\]\s*\.addr\s*="
            r"\s*\(\s*&vram\s*\[\s*ramPtr\s*\]\s*\)\s*;\s*"
            r"ram_tiles_restore\s*\[\s*free_tile_index\s*\]\s*\.tileIndex\s*="
            r"\s*bt\s*;\s*#endif"
        ),
        "TorSpiRestoreWrite(free_tile_index, ramPtr, bt);",
        "BlitSprite restore record",
    )
    text = replace_once(
        text,
        r"(free_tile_index\s*=\s*user_ram_tiles_c\s*;)",
        r"\1\n\tTorSpiRestoreWriteStart(user_ram_tiles_c);",
        "ProcessSprites start",
    )
    text = replace_once(
        text,
        r"(\n\s*/\*[^\n]*[Rr]estore[^\n]*(?:background|BG)[^\n]*\*/)",
        r"\n\tTorSpiRestoreWriteEnd();\1",
        "ProcessSprites end",
    )

    (output_mode / "videoMode3.c").write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
