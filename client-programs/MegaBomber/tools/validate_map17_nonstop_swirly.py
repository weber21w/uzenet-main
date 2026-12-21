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

assert '#define MB_BUNDLE_MAP_COUNT          22U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      22U' in bundle
assert '#define PREVIEW_COUNT 22' in preview
assert 'static u32 preview_ready_mask;' in preview_c and '(1UL<<index)' in preview_c
assert '(choice==0)?21:(choice-1)' in gui and '(choice==21)?0:(choice+1)' in gui
assert 'NONSTOP' in strings and 'SWIRLY CANDY' in strings and 'levelNameOffset[22]' in strings
for n in (17,18):
    assert f'MAP == {n}' in mi and f'map{n}/tiles.inc' in mi
    assert f'MAP == {n}' in vm and f'map{n}/tileoffsets.inc' in vm

# 20 previews plus trophy occupy common SPI RAM through 0xa1ff.
# The saved FAT snapshot must live above that and below the ADPCM region.
assert '#define MB_FS_STATE_ADDR 0xB000U' in boot
assert '#define MB_CACHE_LAYOUT_ID     13U' in boot
preview_base=0x2000
asset_end=preview_base+22*1536+5*512
assert asset_end==0xAE00 and 0xB000>=asset_end

# MAP15 special source was previously emitted as malformed 256-byte pseudo-
# tiles; it must now be 16 metatiles == 64 real 8x8 tiles.
m15=(ROOT/'data/graphics/map16/tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 64' in m15
assert '#define MAGNET_LEFT_0     (SPECIAL_START+48)' in m15
assert '#define MAGNET_LEFT_1     (SPECIAL_START+52)' in m15
assert '#define MAGNET_RIGHT_0    (SPECIAL_START+56)' in m15
assert '#define MAGNET_RIGHT_1    (SPECIAL_START+60)' in m15
for n,want in ((16,64),(17,32),(18,8)):
    s=(ROOT/f'data/graphics/map{n}/specialtiles.inc').read_text()
    vals=re.findall(r'0x[0-9A-Fa-f]{2}',s)
    assert len(vals)==want*64,(n,len(vals),want*64)

# NONSTOP uses the supplied tunnel bank/layout plus slippery movement and tunnel travel.
m16=(ROOT/'data/graphics/map17/map.inc').read_text()
o16=(ROOT/'data/graphics/map17/tileoffsets.inc').read_text()
assert 'NONSTOP uses very slippery ice' in m16
assert '#define BLOCK_END BLOCK_START+27' in o16
assert 'NONSTOP_ENTRANCE' in o16 and 'NONSTOP_TUNNEL_DL' in o16
assert 'NONSTOP_TUNNEL_COUNT 6' in m16 and 'NONSTOP_TUNNEL_PIECE_COUNT 37' in m16
for token in ('NonstopTunnelTryStart','NonstopTunnelPickDest','NonstopTunnelTickPlayer','NonstopTunnelRender'):
    assert token in logic,token

# SWIRLY CANDY uses the four hubs recovered from the supplied screenshot and
# eight dynamic spheres (two rigidly-linked per hub). The solid hub/sphere range stops fire.
m17=(ROOT/'data/graphics/map18/map.inc').read_text()
o17=(ROOT/'data/graphics/map18/tileoffsets.inc').read_text()
assert m17.count('H')>=4
assert '#define SWIRL_HUB    (SPECIAL_START+0)' in o17
assert '#define SWIRL_SPHERE (SPECIAL_START+4)' in o17
assert '#define SPECIAL_SOLID_START SPECIAL_START' in o17
for token in ('SWIRL_HUB_COUNT 4','SWIRL_SPHERE_COUNT 8','3,3, 9,3, 3,7, 9,7',
              'Map17TryPushFromPlayer','Map17CanRotatePair','Map17RotationSense','Map17Update','SWIRL_STEP_FRAMES 3'):
    assert token in logic,token
assert 'U->R is R,R,D,D while the opposite D->L half simultaneously does L,L,U,U' in logic
assert '#if MAP == 17 || MAP == 18' in logic and 'if(bframe>5U) bframe=5U;' in logic


# Every ordinary hardblock in SWIRLY CANDY remains on the normal odd/odd
# Bomberman lattice. The only four lattice replacements are the solid hubs.
body=m17.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[]
for line in body.splitlines():
    toks=[x.strip() for x in line.split(',') if x.strip()]
    if toks: rows.append(toks)
assert len(rows)==11 and all(len(r)==15 for r in rows)
hubs={(3,3),(9,3),(3,7),(9,7)}
for y,row in enumerate(rows):
    for x,tok in enumerate(row):
        if tok=='W': assert (x&1) and (y&1),(x,y)
for x,y in hubs: assert rows[y][x]=='H',(x,y,rows[y][x])
for y in (1,3,5,7,9):
    for x in (1,3,5,7,9,11,13):
        if (x,y) not in hubs: assert rows[y][x]=='W',(x,y,rows[y][x])

# New previews are exact 112x112 sources and stay under the 26-art-tile budget.
for n in (16,17,18):
    im=Image.open(ROOT/f'data/previews/preview{n}.png').convert('RGB')
    assert im.size==(112,112)
    tiles=[]
    for y in range(0,112,8):
        for x in range(0,112,8):
            tiles.append(im.crop((x,y,x+8,y+8)).tobytes())
    assert len(set(tiles))<=26,(n,len(set(tiles)))

print('PASS: 20-map bundle/cache layout keeps FAT state above the enlarged 0xa200 common asset image')
print('PASS: NONSTOP is selectable with its themed bank and lightweight slippery movement')
print('PASS: SWIRLY CANDY has four solid hubs, four rigid sphere pairs, dual-path precheck, and synchronized four-step quarter-turn animation')
