#!/usr/bin/env python3
"""Generate the 16x16 RGB icon consumed by Uzebox packrom."""
from pathlib import Path


PIXELS = (
    "................",
    "....eeeeeeee....",
    "...e11111111e...",
    "..e1222222221e..",
    ".e112111111211e.",
    ".e1121eeee1211e.",
    ".e1121e11e1211e.",
    ".e1121eeee1211e.",
    ".e112111111211e.",
    ".e112222222211e.",
    ".e111111111111e.",
    "..e1111111111e..",
    "...e11111111e...",
    "....eeeeeeee....",
    "................",
    "................",
)

COLORS = {
    ".": (0, 0, 0),
    "1": (32, 96, 224),
    "2": (96, 192, 255),
    "e": (224, 224, 224),
}


def main() -> None:
    output = Path(__file__).resolve().parent.parent / "icon.raw"
    output.write_bytes(
        bytes(component for row in PIXELS for pixel in row for component in COLORS[pixel])
    )
    if output.stat().st_size != 16 * 16 * 3:
        raise SystemExit("icon.raw must be exactly 768 bytes")


if __name__ == "__main__":
    main()
