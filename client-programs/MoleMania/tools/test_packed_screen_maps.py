#!/usr/bin/env python3
"""Run the actual C viewport decoder against every uncompressed source map.

Uses a host C compiler and a stub of Mode 14's column-oriented scrolling VRAM,
including the RAM-tile offset applied by SetTile/GetTile. No AVR is required.
"""
from pathlib import Path
import json
import random
import subprocess

from pack_screen_maps import pack, unpack, ROOT
from validate_compact_tile_banks import parse_arrays
from validate_mode14_target import REQUIRED_MAPS


def main():
    rng = random.Random(14)
    samples = [[0] * 360, [i % 256 for i in range(360)],
               [i % 2 for i in range(360)]]
    samples += [[rng.randrange(256) for _ in range(360)] for _ in range(20)]
    for sample in samples:
        assert unpack(pack(sample), len(sample)) == sample
    source = (ROOT / "MoleMania.c").read_text()
    start = source.index("static void draw_capture(")
    end = source.index("\nstatic void ", start + 1)
    decoder = source[start:end]
    code = ["""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define GB_WIDTH 20
#define GB_HEIGHT 18
#define VIEW_X 0
#define VIEW_Y 0
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
static uint8_t vram[768];
static uint16_t writes;
static const char *tile_table;
static void SetTileTable(const char *p) { tile_table = p; }
static void ClearVram(void) { memset(vram, 36, sizeof(vram)); writes = 0; }
static uint16_t index_at(uint8_t x, uint8_t y) {
    if (x >= GB_WIDTH || y >= GB_HEIGHT) abort();
    return ((uint16_t)(y >> 3) << 8) + x * 8 + (y & 7);
}
static void SetTile(uint8_t x, uint8_t y, uint8_t tile) {
    vram[index_at(x, y)] = tile + 36; ++writes;
}
static uint8_t GetTile(uint8_t x, uint8_t y) {
    return vram[index_at(x, y)] - 36;
}
""", decoder]
    cases = []
    for relative, names in REQUIRED_MAPS.items():
        arrays = parse_arrays(ROOT / relative)
        cases.extend((name, arrays[name]) for name in names)
    room9 = json.loads((ROOT / "data/room9_assets.json").read_text())
    cases.extend((f"room9_{layer}", room9[layer]) for layer in ("surface", "underground"))
    cases.extend((f"synthetic_{i}", sample) for i, sample in enumerate(samples))
    for name, sample in cases:
        for suffix, values in (("expected", sample), ("packed", pack(sample))):
            code.append(f"static const uint8_t {name}_{suffix}[] = {{" +
                        ",".join(str(v) for v in values) + "};")
    code.append("int main(void) { const uint8_t tiles[] = {123};")
    for name, _ in cases:
        code.append(f"""
    draw_capture(tiles, {name}_packed);
    if (writes != 360 || tile_table != (const char *)tiles) return 1;
    for (uint16_t cell = 0; cell < 360; ++cell) {{
        if (GetTile(cell % 20, cell / 20) != {name}_expected[cell]) {{
            fprintf(stderr, "{name} mismatch at %u\\n", cell); return 1;
        }}
    }}
""")
    code.append(f'puts("PASS actual C decoder: {len(cases)} maps, Mode 14 VRAM layout and RAM tile offsets"); return 0; }}')
    directory = ROOT / "build/tests"
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / "packed_maps.c"
    path.write_text("\n".join(code))
    executable = directory / "packed_maps"
    subprocess.run(["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", str(path), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    main()
