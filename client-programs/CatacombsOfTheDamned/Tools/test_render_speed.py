#!/usr/bin/env python3
"""Verify horizon and Standard/EX projection-table build modes."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]

def s8(value: int) -> int:
    value &= 0xFF
    return value - 256 if value & 0x80 else value

def table_values(path: Path) -> list[int]:
    text = path.read_text()
    wide_text = text.split("projectionScaleLUTWide", 1)[1]
    wide_body = wide_text[wide_text.index("{") + 1:wide_text.index("};")]
    byte_text = text.split("projectionScaleLUTByte", 1)[1]
    byte_body = byte_text[byte_text.index("{") + 1:byte_text.index("};")]
    return [int(v) for v in re.findall(r"\b\d+\b", wide_body + "," + byte_body)]

def legacy_values(path: Path) -> list[int]:
    text = path.read_text()
    body = text[text.index("{") + 1:text.rindex("}")]
    return [int(v) for v in re.findall(r"\b\d+\b", body)]

def main() -> None:
    source = (ROOT / "Draw.c").read_text()
    make = (ROOT / "default" / "Makefile").read_text()
    compact = ROOT / "Generated" / "ProjectionScaleLUT.inc.h"
    ex = ROOT / "Generated" / "ProjectionScaleLUTEx.inc.h"
    legacy = ROOT / "Generated" / "ProjectionScaleLUTLegacy.inc.h"

    assert "tiltProduct -= tiltStep;" in source
    assert "#elif EX_COMPACT_PROJECTION_LUT" in source
    assert 'include "Generated/ProjectionScaleLUTEx.inc.h"' in source
    assert "override EX_COMPACT_PROJECTION_LUT := 1" in make
    assert "PROJECTION_SCALE_LUT_SIZE 4096" in compact.read_text()
    assert "PROJECTION_SCALE_LUT_SIZE 2048" in ex.read_text()

    for tilt in range(-128, 128):
        for bob in range(-128, 128):
            product = 64 * tilt
            base = s8(32 + bob)
            for x in range(128):
                original = s8(32 + (((64 - x) * tilt) >> 8) + bob)
                incremental = s8(base + (product >> 8))
                assert original == incremental
                product -= tilt

    legacy_v = legacy_values(legacy)
    compact_v = table_values(compact)
    ex_v = table_values(ex)
    assert len(legacy_v) == 4096
    assert compact_v == legacy_v
    assert len(ex_v) == 2048
    assert ex_v == legacy_v[:2048]
    full_bytes = 66 * 2 + (4096 - 66)
    ex_bytes = 66 * 2 + (2048 - 66)
    assert full_bytes - ex_bytes == 2048
    print("EX projection LUT saves exactly 2048 ROM bytes; prefix is exact")

if __name__ == "__main__":
    main()
