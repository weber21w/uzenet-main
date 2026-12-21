#!/usr/bin/env python3
"""Validate the PER USUAL insertion and complete +1 gameplay-map renumber."""
from pathlib import Path
import re
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / 'data' / 'graphics'

names = [
    'PER USUAL',
    'FACTORY FLOOR',
    'IGLOO ARENA',
    'TREETOPS',
    'MANIC MINECART',
    'SANDMAN',
    'SEESAW',
    'TRAPDOOR',
    'ATOP FUNGUS',
    'HIDE SEEK BOOM',
    'CLANK CLANK',
    'RING OF FIRE',
    'ROAD CLOSED',
    'STRANGE LOOP',
    'CONTRAPTION',
    'CLIFF PUNCH',
    'MAGNETRON',
    'NONSTOP',
    'SWIRLY CANDY',
    'MOVE N GROVE',
]

# Every map directory exists and there are no gaps in 0..19.
for n in range(20):
    d = GFX / f'map{n}'
    assert d.is_dir(), f'missing map{n}'
    for fn in ('defines.inc', 'tileoffsets.inc', 'tiles.inc', 'map.inc'):
        assert (d / fn).is_file(), f'map{n} missing {fn}'

# Stage selector strings are exactly in the requested new order.
strings = (ROOT / 'data' / 'strings.inc').read_text()
pos = -1
for n, name in enumerate(names):
    token = f'"{name}'
    newpos = strings.find(token, pos + 1)
    assert newpos >= 0, f'missing stage name {n}: {name}'
    assert newpos > pos, f'stage name out of order: {name}'
    pos = newpos
assert 'levelNameOffset[22]' in strings
assert 'levelNameX[22]' in strings

# New MAP0 is deliberately a conventional, gimmick-free arena.
m0 = GFX / 'map0'
assert Image.open(m0 / 'leveltiles.png').size == (16, 560)
defs0 = (m0 / 'defines.inc').read_text()
offs0 = (m0 / 'tileoffsets.inc').read_text()
assert '#define NUMSPECIALTILES 0' in defs0
assert '#define NUM_SPECIAL_TILES 0' in offs0
for s in (
    '#define SPECIAL_SOLID_START 255',
    '#define SPECIAL_SOLID_END 254',
    '#define SPECIAL_FOREGROUND_START 255',
    '#define SPECIAL_FOREGROUND_END 254',
    '#define SPECIAL_OCCLUSION_START 255',
    '#define SPECIAL_OCCLUSION_END 254',
):
    assert s in offs0, f'PER USUAL should have no active special range: {s}'
assert (m0 / 'specialsprites.png').stat().st_size > 0

# Distinctive source/generated markers confirm that the old maps landed at +1.
markers = {
    3: 'tree_source.png',       # TREETOPS
    4: 'minecart_debris_source.png',
    5: 'sandman.png',
    6: 'seesaw.png',
    10: 'seesaw.png',          # CLANK CLANK
    15: 'grass_source.png',
    16: 'leveltiles.png',
    19: 'reference.png',       # MOVE N GROVE
}
for n, fn in markers.items():
    assert (GFX / f'map{n}' / fn).is_file(), f'map{n} missing shift marker {fn}'
assert 'SWIRL_HUB' in (GFX / 'map18' / 'tileoffsets.inc').read_text()
assert 'NONSTOP_HOLE' in (GFX / 'map17' / 'tileoffsets.inc').read_text()
assert 'MNG_ARROW_UP' in (GFX / 'map19' / 'tileoffsets.inc').read_text()
assert 'MAGNET_LEFT_0' in (GFX / 'map16' / 'map.inc').read_text()

# Selector and bundle dimensions track all twenty-two arenas.
gui = (ROOT / 'gui.h').read_text()
assert 'if(choice>21)' in gui
assert '(choice==0)?21:(choice-1)' in gui
assert '(choice==21)?0:(choice+1)' in gui
bundle = (ROOT / 'bundle.h').read_text()
preview = (ROOT / 'previewstream.h').read_text()
assert '#define MB_BUNDLE_MAP_COUNT          22U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      22U' in bundle
assert '#define PREVIEW_COUNT 22' in preview

# Twenty-two previews plus trophy/title consume through 0xadff.
# 0x2000 music + 22*0x600 preview slots + 5*0x200 trophy = 0xae00 exclusive.
asset_end_exclusive = 0x2000 + 22 * 1536 + 5 * 512
assert asset_end_exclusive == 0xAE00
bootfs = (ROOT / 'bootfs.c').read_text()
assert '#define MB_FS_STATE_ADDR 0xB000U' in bootfs
assert '#define MB_CACHE_LAYOUT_ID     13U' in bootfs
assert 0xB000 >= asset_end_exclusive
assert 0xB000 < 0x20000

# Bundle/release scripts must agree on 22 maps.
for fn in ('build_uze_bundle.py', 'verify_bundle_identity.py', 'verify_release_pair.py'):
    s = (ROOT / 'tools' / fn).read_text()
    assert re.search(r'MAP_COUNT\s*=\s*22\b', s), f'{fn} MAP_COUNT != 22'
for fn in ('build_uze_bundle.py', 'verify_release_pair.py'):
    s = (ROOT / 'tools' / fn).read_text()
    assert re.search(r'PREVIEW_COUNT\s*=\s*22\b', s), f'{fn} PREVIEW_COUNT != 22'

# The actual preview payload filenames must cover all twenty-two positions.
for n in range(22):
    fn = f'PREVIEW{n}.DAT' if n < 10 else f'PREV{n}.DAT'
    assert (ROOT / 'default' / fn).is_file(), f'missing {fn}'

# MAP0 still owns parent-ROM filesystem/cache/menu infrastructure.  No gameplay
# file may accidentally retain old CONVEYOR-era MAP0 branches after the shift.
gameplay_files = (
    'gamedefines.h', 'input.h', 'functiondefs.h', 'logic.h',
    'render.h', 'rendermisc.h', 'kernel/videoMode3/videoMode3core.s',
)
map0_re = re.compile(r'\bMAP\s*(?:==|!=|<=|>=|<|>)\s*0\b')
for fn in gameplay_files:
    s = (ROOT / fn).read_text()
    assert not map0_re.search(s), f'old gameplay MAP0 condition survived in {fn}'
for fn in ('bootfs.c', 'bootfs.h', 'adpcm_audio.c', 'engine.h', 'gui.h'):
    s = (ROOT / fn).read_text()
    assert re.search(r'\bMAP\s*==\s*0\b', s), f'parent MAP0 infrastructure missing from {fn}'

# Mode-3 and graphics include ladders cover every new index.
for fn in ('data/graphics/mapincludes.inc', 'kernel/videoMode3/videoMode3.c'):
    s = (ROOT / fn).read_text()
    for n in range(22):
        assert f'MAP == {n}' in s, f'{fn} missing MAP {n}'

# The Windows emulator executable is intentionally not part of default/.
assert not (ROOT / 'default' / 'cuzebox.exe').exists(), 'default/cuzebox.exe must not be packaged'

print('PASS: PER USUAL is gimmick-free MAP0 and all nineteen previous arenas are shifted to MAP1..MAP19')
print('PASS: selector, previews, bundle, cache/FAT layout, and compile-time map ladders all use 22 maps')
print('PASS: MAP0 parent infrastructure was preserved while old gameplay MAP0 branches were shifted away')
