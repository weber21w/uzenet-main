#!/usr/bin/env python3
"""Pack gconvert tile output + background maps into Amoebax SD dependency.

Container format (little endian):
  16-byte AXSD header
  N x 16-byte directory entries
  entry payloads

Directory entry type 1 is a background. Its payload is:
  15 * 64 BBGGGRRR tile bytes, then 30 * 26 map bytes.
Source .map values 0..14 select user RAM tiles; 0xff means ROM blank.
The packed payload translates 0xff to the final raw Mode 3 VRAM blank index
(the build-selected RAM_TILES_COUNT), so the runtime can read all 780 map bytes directly into vram[].
"""
from pathlib import Path
import argparse, re, struct

ROOT = Path(__file__).resolve().parents[1]
D = ROOT / "data" / "sd"
OUT = ROOT / "data" / "amoebax_sd.bin"
THEMES = 7
USER_TILES = 15
TILE_BYTES = 64
MAP_BYTES = 30 * 26
TYPE_BACKGROUND = 1
DEFAULT_RAM_TILES_COUNT = 24


def parse_gconvert_array(path, var):
    text = path.read_text()
    m = re.search(r'\b' + re.escape(var) + r'\s*\[[^\]]*\][^=]*=\s*\{(.*?)\}', text, re.S)
    if not m:
        # Some gconvert releases omit [] after the symbol in their emitted form.
        m = re.search(r'\b' + re.escape(var) + r'\b[^=]*=\s*\{(.*?)\}', text, re.S)
    if not m:
        raise SystemExit(f"cannot find gconvert array {var} in {path}")
    body = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', m.group(1), flags=re.S)
    vals = []
    for tok in re.findall(r'0[xX][0-9a-fA-F]+|\b\d+\b', body):
        v = int(tok, 0)
        if not 0 <= v <= 255:
            raise SystemExit(f"byte out of range in {path}: {v}")
        vals.append(v)
    return bytes(vals)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--ram-tiles-count', type=int, default=DEFAULT_RAM_TILES_COUNT)
    args = ap.parse_args()
    if not USER_TILES <= args.ram_tiles_count <= 255:
        raise SystemExit('ram tile count must cover all user tiles and fit in one byte')
    payloads = []
    for theme in range(THEMES):
        tiles = parse_gconvert_array(D / f"bg{theme}_tiles.inc", f"ax_bg{theme}_tiles")
        if len(tiles) != USER_TILES * TILE_BYTES:
            raise SystemExit(f"bg{theme}: expected {USER_TILES*TILE_BYTES} tile bytes from gconvert, got {len(tiles)}")
        mp = (D / f"bg{theme}.map").read_bytes()
        if len(mp) != MAP_BYTES:
            raise SystemExit(f"bg{theme}: expected {MAP_BYTES} map bytes, got {len(mp)}")
        if any(v != 0xff and v >= USER_TILES for v in mp):
            raise SystemExit(f"bg{theme}: map references user tile >= {USER_TILES}")
        # Convert the source-map blank marker into the final raw non-scrolling
        # Mode 3 VRAM index. User tiles stay as 0..14.
        packed_map = bytes(args.ram_tiles_count if v == 0xff else v for v in mp)
        payloads.append(tiles + packed_map)

    count = len(payloads)
    header_size = 16
    dir_size = count * 16
    offset = header_size + dir_size
    entries = []
    for theme, payload in enumerate(payloads):
        entries.append(struct.pack('<BBBBIIHH', TYPE_BACKGROUND, theme, 0, 0,
                                   offset, len(payload), USER_TILES, (30 << 8) | 26))
        offset += len(payload)
    total = offset
    header = struct.pack('<4sBBBBII', b'AXSD', 1, count, 0, 0, header_size, total)
    assert len(header) == header_size
    OUT.write_bytes(header + b''.join(entries) + b''.join(payloads))
    print(f"wrote {OUT}: {total} bytes ({count} backgrounds)")


if __name__ == '__main__':
    main()

