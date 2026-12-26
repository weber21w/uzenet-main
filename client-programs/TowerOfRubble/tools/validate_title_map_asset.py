#!/usr/bin/env python3
"""Validate the SD title asset and its direct-to-vram 5-bit redraw path."""
from __future__ import annotations
import argparse
import importlib.util
import re
import tempfile
from pathlib import Path


def need(cond: bool, msg: str) -> None:
    if not cond:
        raise SystemExit(f'FAIL: {msg}')


def load_module(name: str, path: Path):
    spec = importlib.util.spec_from_file_location(name, path)
    if spec is None or spec.loader is None:
        raise SystemExit(f'FAIL: cannot import {path}')
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def unpack5(data: bytes, count: int) -> list[int]:
    out: list[int] = []
    bits = 0
    nbits = 0
    src = 0
    while len(out) < count:
        while nbits < 5:
            bits |= data[src] << nbits
            src += 1
            nbits += 8
        out.append(bits & 31)
        bits >>= 5
        nbits -= 5
    return out


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('--project', type=Path, default=Path(__file__).resolve().parents[1])
    ns = ap.parse_args()
    root = ns.project.resolve()
    build = load_module('title_build', root / 'tools/build_title_map_raw.py')
    append = root / 'tools/append_title_map.py'

    original = build.expand_title_map((root / 'data/inc/tiles.inc').read_text())
    packed = (root / 'data/generated/title-map.raw').read_bytes()
    need(len(original) == 480, 'original title does not expand to 480 tiles')
    need(len(packed) == 300, f'packed title is {len(packed)} bytes, expected 300')
    need(unpack5(packed, 480) == original, '5-bit title does not reproduce DrawMapRLE output exactly')

    # Test the post-dconvert append mechanics on a fake non-sector-aligned DAT.
    with tempfile.TemporaryDirectory() as td:
        td = Path(td)
        dat = td / 'TOWERUBL.DAT'
        title = td / 'title.raw'
        header = td / 'title-map-layout.h'
        dat.write_bytes(bytes((i * 17 + 3) & 0xff for i in range(12345)))
        title.write_bytes(packed)
        import subprocess
        subprocess.run([
            'python3', str(append), '--dat', str(dat), '--title', str(title), '--header', str(header)
        ], check=True, stdout=subprocess.DEVNULL)
        text = header.read_text()
        m = re.search(r'TOR_TITLE_MAP_SECTOR\s+(\d+)U', text)
        need(m is not None, 'generated title sector macro missing')
        sector = int(m.group(1))
        blob = dat.read_bytes()
        need(len(blob) % 512 == 0, 'appended DAT is not sector aligned')
        need(blob[sector * 512:sector * 512 + 300] == packed, 'appended title bytes are wrong')
        need('#define TOR_TITLE_MAP_BYTES 300U' in text, 'generated packed size macro wrong')
        need('#define TOR_TITLE_MAP_TILES 480U' in text, 'generated tile count macro wrong')

    c = (root / 'TowerOfRubble.c').read_text()
    need('static u8 tor_title_map_packed[TOR_TITLE_MAP_BYTES];' not in c,
         'obsolete persistent 300-byte SRAM title cache still present')
    need('TorLoadTitleMapFromSd' not in c,
         'obsolete one-time title SRAM load still present')
    need('TorReadTitleMapSector' in c and 'FS_Read_Sector(&sd_struct)' in c,
         'title sector is not read directly for redraw')
    need('TorSpiRamReadWindowed(TOR_SPI_TITLE_MAP_ADDR' not in c,
         'title redraw still depends on runtime SPI RAM')
    draw = c[c.index('static void TorDrawTitleMap(void){'):c.index('static void TorClearScreenToRomBlank')]
    need('ram_tiles[src++]' in draw and 'bit_count -= 5U' in draw,
         'title redraw is not using the 5-bit SD sector decoder')
    need('tile ? (u8)(tile+RAM_TILES_COUNT) : TorStarMapTile(i)' in draw,
         'blank title cells are not filled with deterministic stars')

    print('PASS: title SD/vram asset')
    print('  original 30x16 DrawMapRLE output reproduced exactly')
    print('  480 tile IDs -> 300-byte 5-bit SD asset')
    print('  redraw decodes directly from sector buffer to vram[]')


if __name__ == '__main__':
    main()
