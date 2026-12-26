#!/usr/bin/env python3
"""Regression for restoring the original island-dissolve cadence."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def define(name: str) -> int:
    match = re.search(rf"#define\s+{name}\s+(\d+)", HEADER)
    if match is None:
        raise AssertionError(f"{name} not found")
    return int(match.group(1))


def main() -> None:
    if define("TOR_DISSOLVE_FIRST_DROP") != 11:
        raise AssertionError("first dissolve must occur at primary drop 11")
    if define("TOR_DISSOLVE_REPEAT_DROPS") != 10:
        raise AssertionError("dissolve must repeat every 10 primary drops")
    print("PASS: Pass 27 original dissolve cadence restored")


if __name__ == "__main__":
    main()
