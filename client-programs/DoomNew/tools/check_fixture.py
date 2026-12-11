#!/usr/bin/env python3
"""Dependency-free structural validation of doom_reference_frames.h."""
from pathlib import Path
import re
import sys

p = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parents[1] / "doom_reference_frames.h")
s = p.read_text()

def array(name):
    m = re.search(rf"{name}\[[^\]]+\][^=]*=\s*\{{(.*?)\}};", s, re.S)
    if not m:
        raise SystemExit(f"missing {name}")
    return [int(x) for x in re.findall(r"\b(\d+)u?\b", m.group(1))]

offsets = array("doom_ref_offsets")
counts = array("doom_ref_counts")
lines = array("doom_ref_lines")
expected_counts = [15,16,21,22,28,35,48,48,49,47,51,55,65,65,69,73,
                   71,74,72,67,67,57,52,51,51,50,48,38,30,26,22,19,
                   20,13,9,9,10,9,9,9,9,9,7,5,4,4,5,5,5,5,5,4,4,5,
                   7,9,9,9,9,9,10,9,9,9]
assert counts == expected_counts
assert len(offsets) == 65
assert offsets[0] == 0 and offsets[-1] == 1755
assert all(offsets[i+1] - offsets[i] == counts[i] for i in range(64))
assert len(lines) == 1755 * 4
for i in range(0, len(lines), 4):
    x0,y0,x1,y1 = lines[i:i+4]
    assert 0 <= x0 < 128 and 0 <= x1 < 128
    assert 0 <= y0 < 64 and 0 <= y1 < 64
print("fixture OK: 64 frames, 1755 lines, 7020 endpoint bytes")
