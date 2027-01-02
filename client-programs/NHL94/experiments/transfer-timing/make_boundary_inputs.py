#!/usr/bin/env python3
"""Write the controlled original-reference queue inputs; no game or device I/O."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True)
    a = p.parse_args()
    cases = []

    def add(items, budget, ready=1, palette=0, head=0):
        cases.append((head, (head + 8 * len(items)) & 0x3ff,
                      budget, palette, ready, items))

    for kind in [0, 1, 0xfe, 0xff, 0xfd, 0xfc, 0xfb, 0xfa]:
        overhead = 102 if kind < 128 else 92 if kind in (254, 255) else (
            120 if kind == 253 else 121 if kind == 252 else 125)
        for length in [1, 32, 256]:
            need = overhead + (0 if kind in (254, 255) else length)
            budgets = sorted({0, overhead - 1, overhead, need - 1,
                              need, need + 621, need + 622})
            for budget in budgets:
                for ready in [0, 1]:
                    add([(kind, length)], budget, ready,
                        head=1016 if length == 32 else 0)
    for palette in [0, 1, 32, 512]:
        for budget in [0, 1, 71, 72, 73, 511, 512, 621, 622, 623, 5843]:
            for ready in [0, 1]:
                add([], budget, ready, palette)
    for head in [0, 1008, 1016]:
        for palette in [0, 32]:
            for budget in [102, 133, 134, 267, 268, 889, 890, 5843]:
                add([(1, 32), (1, 32)], budget, 1, palette, head)

    data = bytearray(b"NH94DMI1" + struct.pack("<I", len(cases)))
    for head, tail, budget, palette, ready, items in cases:
        data += struct.pack("<6I", head, tail, budget, palette, ready, len(items))
        for item in items:
            data += struct.pack("<HH", *item)
    a.out.parent.mkdir(parents=True, exist_ok=True)
    a.out.write_bytes(data)
    print(json.dumps(dict(cases=len(cases), sha256=hashlib.sha256(data).hexdigest())))


if __name__ == "__main__":
    main()
