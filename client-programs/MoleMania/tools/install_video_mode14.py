#!/usr/bin/env python3
"""Install the project-local Mode 14 implementation into an Uzebox kernel tree."""

from __future__ import annotations

import argparse
import re
import shutil
from pathlib import Path

MODE_FILES = (
    "videoMode14.c",
    "videoMode14.def.h",
    "videoMode14.h",
    "videoMode14core.s",
    "uzeboxlogo_8x8.map.inc",
    "uzeboxlogo_8x8.pic.inc",
)


def patch_defines(defines_path: Path) -> bool:
    text = defines_path.read_text()
    if re.search(r"#elif\s+VIDEO_MODE\s*==\s*14\b", text):
        return False

    pattern = re.compile(
        r'(#(?:el)?if\s+VIDEO_MODE\s*==\s*13\s*\r?\n'
        r'\s*#include\s+"videoMode13/videoMode13\.def\.h"\s*\r?\n)'
    )
    match = pattern.search(text)
    if not match:
        raise RuntimeError(
            f"could not find the Mode 13 selector in {defines_path}; "
            "add the Mode 14 selector manually"
        )

    newline = "\r\n" if "\r\n" in text else "\n"
    addition = (
        f"#elif VIDEO_MODE == 14{newline}"
        f'#include "videoMode14/videoMode14.def.h"{newline}'
    )
    text = text[: match.end()] + addition + text[match.end() :]
    defines_path.write_text(text)
    return True


def validate_kernel(kernel: Path) -> None:
    required = {
        "defines.h": "VIDEO_MODE == 13",
        "uzeboxVideoEngineCore.s": "VMODE_ASM_SOURCE",
        "uzeboxVideoEngine.c": "VMODE_C_SOURCE",
    }
    for filename, marker in required.items():
        path = kernel / filename
        if not path.is_file():
            raise FileNotFoundError(f"missing Uzebox kernel file: {path}")
        if marker not in path.read_text(errors="replace"):
            raise RuntimeError(f"{path} does not contain {marker}")


def install(kernel: Path, mode: Path) -> None:
    validate_kernel(kernel)
    for filename in MODE_FILES:
        source = mode / filename
        if not source.is_file():
            raise FileNotFoundError(f"missing Mode 14 source file: {source}")

    target = kernel / "videoMode14"
    target.mkdir(parents=True, exist_ok=True)
    for filename in MODE_FILES:
        shutil.copy2(mode / filename, target / filename)

    selector_added = patch_defines(kernel / "defines.h")
    print(f"installed Mode 14 in {target}")
    if selector_added:
        print("added VIDEO_MODE=14 selector to kernel/defines.h")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--kernel", required=True, type=Path)
    parser.add_argument("--mode", required=True, type=Path)
    args = parser.parse_args()
    install(args.kernel.resolve(), args.mode.resolve())


if __name__ == "__main__":
    main()
