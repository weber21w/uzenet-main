#!/usr/bin/env python3
from pathlib import Path
import re

source = (Path(__file__).resolve().parents[1] / "ba_game.c").read_text()
patterns = [
    r"board\s*\[[^\n]+?\]\s*(?:==|!=)\s*g->ai_color_to_clear",
    r"g->ai_color_to_clear\s*(?:==|!=)\s*[^\n]*board\s*\[",
]
for pattern in patterns:
    if re.search(pattern, source):
        raise SystemExit("packed AI color is compared directly to a board cell")
print("packed AI comparison contract: ok")
