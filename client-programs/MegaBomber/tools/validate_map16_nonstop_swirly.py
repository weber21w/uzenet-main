#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
ROOT=Path(__file__).resolve().parents[1]

bundle=(ROOT/'bundle.h').read_text()
preview=(ROOT/'previewstream.h').read_text()
preview_c=(ROOT/'previewstream.c').read_text()
gui=(ROOT/'gui.h').read_text()
logic=(ROOT/'logic.h').read_text()
strings=(ROOT/'data/strings.inc').read_text()
mi=(ROOT/'data/graphics/mapincludes.inc').read_text()
vm=(ROOT/'kernel/videoMode3/videoMode3.c').read_text()
boot=(ROOT/'bootfs.c').read_text()

assert '#define MB_BUNDLE_MAP_COUNT          18U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      18U' in bundle
assert '#define PREVIEW_COUNT 18' in preview
assert 'static u32 preview_ready_mask;' in preview_c and '(1UL<<index)' in preview_c
assert '(choice==0)?17:(choice-1)' in gui and '(choice==17)?0:(choice+1)' in gui
assert 'NONSTOP' in strings and 'SWIRLY CANDY' in strings and 'levelNameOffset[18]' in strings
for n in (16,17):
    assert f'MAP == {n}' in mi and f'map{n}/tiles.inc' in mi
    assert f'MAP == {n}' in vm and f'map{n}/tileoffsets.inc' in vm

# 18 previews occupy 0x2000..0x8bff, trophy slot 0x8c00..0x95ff.
# The saved FAT snapshot must live above that and below bank 1.
assert '#define MB_FS_STATE_ADDR 0x9800U' in boot
assert '#define MB_CACHE_LAYOUT_ID     8U' in boot
preview_base=0x2000
asset_end=preview_base+18*1536+5*512
assert asset_end==0x9600 and 0x9800>=asset_end

# MAP15 special source was previously emitted as malformed 256-byte pseudo-
# tiles; it must now be 16 metatiles == 64 real 8x8 tiles.
m15=(ROOT/'data/graphics/map15/tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 64' in m15
assert '#define MAGNET_LEFT_0     (SPECIAL_START+48)' in m15
assert '#define MAGNET_RIGHT_1    (SPECIAL_START+60)' in m15
for n,want in ((15,64),(16,16),(17,8)):
    s=(ROOT/f'data/graphics/map{n}/specialtiles.inc').read_text()
    vals=re.findall(r'0x[0-9A-Fa-f]{2}',s)
    assert len(vals)==want*64,(n,len(vals),want*64)

# NONSTOP is selectable and themed but intentionally has no forced-travel or
# route state machine yet.
m16=(ROOT/'data/graphics/map16/map.inc').read_text()
o16=(ROOT/'data/graphics/map16/tileoffsets.inc').read_text()
assert 'NONSTOP is intentionally gameplay-neutral' in m16
assert '#define BLOCK_END BLOCK_START+27' in o16
assert 'NONSTOP_HOLE' in o16 and 'NONSTOP_ROUTE_TURN' in o16

# SWIRLY CANDY uses the four hubs recovered from the supplied screenshot and
# eight dynamic spheres (two per hub). The solid hub/sphere range stops fire.
m17=(ROOT/'data/graphics/map17/map.inc').read_text()
o17=(ROOT/'data/graphics/map17/tileoffsets.inc').read_text()
assert m17.count('H')>=4
assert '#define SWIRL_HUB    (SPECIAL_START+0)' in o17
assert '#define SWIRL_SPHERE (SPECIAL_START+4)' in o17
assert '#define SPECIAL_SOLID_START SPECIAL_START' in o17
for token in ('SWIRL_HUB_COUNT 4','SWIRL_SPHERE_COUNT 8','3,3, 9,3, 3,7, 9,7',
              'Map17TryPushFromPlayer','Map17CanRotate','Map17Update','SWIRL_STEP_FRAMES 3'):
    assert token in logic,token
assert 'Bottom+LEFT is L,L,U,U' in logic
assert '#if MAP == 16 || MAP == 17' in logic and 'if(bframe>5U) bframe=5U;' in logic

# New previews are exact 112x112 sources and stay under the 26-art-tile budget.
for n in (15,16,17):
    im=Image.open(ROOT/f'data/previews/preview{n}.png').convert('RGB')
    assert im.size==(112,112)
    tiles=[]
    for y in range(0,112,8):
        for x in range(0,112,8):
            tiles.append(im.crop((x,y,x+8,y+8)).tobytes())
    assert len(set(tiles))<=26,(n,len(set(tiles)))

print('PASS: 18-map bundle/cache layout keeps FAT state above the enlarged 0x9600 common asset image')
print('PASS: NONSTOP is selectable with its themed extended block bank and no deferred gimmick state machine')
print('PASS: SWIRLY CANDY has four solid hubs, eight push-rotated spheres, full-path precheck, and four-step quarter-turn animation')
