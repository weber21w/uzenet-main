#!/usr/bin/env python3
"""Build MegaBomber's appended UZE dependency/container.

Both release editions use a dedicated Mode-1 BASE/title UZE as the parent and
store MAP0..28 in the dependency.  --intro-parent is retained as the historical
command-line spelling for that dedicated parent layout. Every map is padded to
one 121-sector record, followed by the common asset image and optional ADPCM.
"""
from pathlib import Path
import argparse, struct

SECTOR = 512
ROM_BYTES = 512 + 61440
ROM_SECTORS = ROM_BYTES // SECTOR
assert ROM_BYTES == 61952 and ROM_SECTORS == 121
MAP_COUNT = 29
MUSIC_SLOT = 72 * SECTOR
PREVIEW_SLOT = 5 * SECTOR
PREVIEW_COUNT = 29
TROPHY_SLOT = 5 * SECTOR
SETUP_SLOT = 6 * SECTOR
ASSET_BYTES = MUSIC_SLOT + PREVIEW_COUNT * PREVIEW_SLOT + TROPHY_SLOT + SETUP_SLOT

LEVEL_NAMES = [
    "PER USUAL", "FACTORY FLOOR", "IGLOO ARENA", "NINJA HOUSE",
    "MANIC MINECART", "SANDMAN", "SEESAW", "TRAPDOOR",
    "FUNGII JUMP", "HIDE SEEK BOOM", "CLANK CLANK", "RING OF FIRE",
    "ROAD CLOSED", "STRANGE LOOP", "CONTRAPTION", "CLIFF PUNCH",
    "MAGNETRON", "NONSTOP", "SWIRLY CANDY", "MOVE N GROVE",
    "MYSTERY CART", "DECKED OUT", "CURVEBOMB", "CHOCOLATE WARP",
    "PIPE PANIC", "FOREST MAZE", "ANCIENT CASTLE", "SOUTH POLE",
    "PYRAMID PANIC",
]
PREVIEW_META_BYTES = 16
SETUP_BYTES = 30 * 22 + 32 * 64



def read_uze(path: Path) -> bytes:
    b = path.read_bytes()
    if len(b) < 512 or b[:6] != b'UZEBOX':
        raise SystemExit(f'{path}: not a valid UZE file')
    prog = struct.unpack_from('<I', b, 8)[0]
    dep = struct.unpack_from('<I', b, 0x195)[0]
    if prog > 61440:
        raise SystemExit(f'{path}: program size {prog} exceeds 60K')
    if dep:
        raise SystemExit(f'{path}: embedded map UZE unexpectedly has a dependency ({dep} bytes)')
    if len(b) > ROM_BYTES:
        raise SystemExit(f'{path}: {len(b)} bytes exceeds one {ROM_BYTES}-byte map record')
    # 0xff matches packrom's program/dependency alignment padding.
    return b + bytes([0xff]) * (ROM_BYTES - len(b))


def fit(path: Path, size: int, label: str, pad: int = 0x00) -> bytes:
    b = path.read_bytes()
    if len(b) > size:
        raise SystemExit(f'{path}: {label} is {len(b)} bytes, slot is only {size}')
    return b + bytes([pad]) * (size - len(b))


def fit_preview(path: Path, index: int) -> bytes:
    # The last 16 bytes of every fixed 2560-byte preview slot are reserved for
    # the NUL-terminated stage name. Preview art may use all bytes before it.
    raw = path.read_bytes()
    raw_limit = PREVIEW_SLOT-PREVIEW_META_BYTES
    if len(raw) > raw_limit:
        raise SystemExit(f'{path}: preview {index} overlaps stage metadata ({len(raw)} > {raw_limit})')
    b = bytearray(raw + bytes(PREVIEW_SLOT-len(raw)))
    name = LEVEL_NAMES[index].encode('ascii')
    if len(name) >= PREVIEW_META_BYTES:
        raise SystemExit(f'preview {index} name too long: {LEVEL_NAMES[index]!r}')
    b[-PREVIEW_META_BYTES:] = name + bytes(PREVIEW_META_BYTES-len(name))
    return bytes(b)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--maps-dir', type=Path, required=True)
    ap.add_argument('--map-prefix', default='MBMAP')
    ap.add_argument('--music', type=Path)
    ap.add_argument('--no-midi', action='store_true', help='zero-fill the legacy MUSIC.DAT slot')
    ap.add_argument('--trophy', type=Path, required=True)
    ap.add_argument('--previews-dir', type=Path, required=True)
    ap.add_argument('--setup', type=Path, required=True)
    ap.add_argument('--adpcm', type=Path)
    ap.add_argument('--intro-parent', action='store_true', help='dependency contains MAP0..28 because the top-level UZE is a dedicated BASE/title ROM')
    a = ap.parse_args()

    setup = a.setup.read_bytes()
    if len(setup) != SETUP_BYTES:
        raise SystemExit(f'{a.setup}: setup template is {len(setup)} bytes, expected {SETUP_BYTES}')

    out = bytearray()
    first_map = 0 if a.intro_parent else 1
    for n in range(first_map, MAP_COUNT):
        out += read_uze(a.maps_dir / f'{a.map_prefix}{n}.UZE')

    if a.no_midi:
        out += bytes(MUSIC_SLOT)
    else:
        if a.music is None:
            raise SystemExit('--music is required unless --no-midi is used')
        out += fit(a.music, MUSIC_SLOT, 'MUSIC.DAT slot')
    for n in range(PREVIEW_COUNT):
        name = f'PREVIEW{n}.DAT' if n < 10 else f'PREV{n}.DAT'
        out += fit_preview(a.previews_dir / name, n)
    out += fit(a.trophy, TROPHY_SLOT, 'TROPHY.DAT slot')
    out += fit(a.setup, SETUP_SLOT, 'SETUP.DAT slot')

    if a.adpcm:
        adpcm = a.adpcm.read_bytes()
        out += adpcm
        if len(out) % SECTOR:
            out += bytes([0]) * (SECTOR - (len(out) % SECTOR))
    map_records = MAP_COUNT if a.intro_parent else (MAP_COUNT - 1)
    want = map_records * ROM_BYTES + ASSET_BYTES + (0 if not a.adpcm else ((a.adpcm.stat().st_size + SECTOR - 1)//SECTOR)*SECTOR)
    if len(out) != want:
        raise AssertionError((len(out), want))
    if len(out) % SECTOR:
        raise AssertionError('bundle must be sector aligned')

    a.output.write_bytes(out)
    print(f'{a.output}: {len(out)} bytes / {len(out)//SECTOR} sectors')
    if a.intro_parent:
        print(f'  MAP0..28: {MAP_COUNT*ROM_BYTES} bytes')
    else:
        print(f'  legacy MAP1..28: {(MAP_COUNT-1)*ROM_BYTES} bytes')
    print(f'  assets:    {ASSET_BYTES} bytes')
    if a.adpcm:
        print(f'  ADPCM:     {a.adpcm.stat().st_size} bytes ({((a.adpcm.stat().st_size+SECTOR-1)//SECTOR)} sectors padded)')
    print(f'  final self-contained UZE size after packrom parent: {ROM_BYTES+len(out)} bytes')


if __name__ == '__main__':
    main()
