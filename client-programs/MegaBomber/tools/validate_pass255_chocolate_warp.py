#!/usr/bin/env python3
"""Static regression checks for pass255 / MAP23 CHOCOLATE WARP."""
from pathlib import Path
from PIL import Image
import hashlib,re

R=Path(__file__).resolve().parents[1]
M23=R/'data'/'graphics'/'map23'

# User-supplied canonical strip is retained byte-for-byte.
p=M23/'leveltiles.png'
assert hashlib.sha256(p.read_bytes()).hexdigest()=='8a10b18bd535c118daff85ad1f8be877946317d6bef2cf535e8c6b00d45b4c10'
with Image.open(p) as im:
    assert im.size==(16,640)

# Source cells 36..39 are exactly the four flash-backed warp frames.
off=(M23/'tileoffsets.inc').read_text()
for token in ('CHOC_WARP_RED0','CHOC_WARP_RED1','CHOC_WARP_BLUE0','CHOC_WARP_BLUE1'):
    assert token in off
assert '#define NUM_SPECIAL_TILES 16' in off
assert 'ram_tiles' not in off.lower()

# The four anchors match SANDMAN's warp positions. Colors are diagonal pairs:
# red top-left/bottom-right, blue top-right/bottom-left.
def cells(path):
    txt=path.read_text()
    body=re.search(r'const char GameMaps\[\] PROGMEM\s*=\s*\{(.*?)\};',txt,re.S).group(1)
    toks=[x.strip() for x in body.replace('\n','').split(',') if x.strip()]
    assert len(toks)==15*11
    return toks
m5=cells(R/'data'/'graphics'/'map5'/'map.inc')
m23=cells(M23/'map.inc')
sand={(i%15,i//15) for i,t in enumerate(m5) if t=='Q'}
red={(i%15,i//15) for i,t in enumerate(m23) if t=='R'}
blue={(i%15,i//15) for i,t in enumerate(m23) if t=='U'}
assert sand=={(2,2),(10,2),(2,8),(10,8)}
assert red=={(2,2),(10,8)}
assert blue=={(10,2),(2,8)}
assert red|blue==sand
# Every arrival has the authored inward escape floor.
for xy in ((3,2),(9,2),(3,8),(9,8)):
    assert m23[xy[1]*15+xy[0]]=='F'

logic=(R/'logic.h').read_text()
for token in (
    '#if MAP == 23','CHOC_WARP_FRAME_TICKS 16','choc_warp_frame^=1',
    'u8 dst=(u8)here^3U','player_x[p]=dx;','player_y[p]=dy;',
    'choc_warp_lock|=(u8)(1<<p);','ChocolateWarpRestoreSubTile',
    'ChocolateWarpUpdate();','EX_SFX_NR(MB_SFX_TELEPORT)'):
    assert token in logic, token
# No sink/hidden/rise/blink state exists in the MAP23 block.
blk=logic.split('#if MAP == 23',1)[1].split('#endif',1)[0]
for forbidden in ('MAP4_PORTAL_PHASE_SINK','MAP4_PORTAL_PHASE_HIDDEN','MAP4_PORTAL_PHASE_RISE','strange_portal_blink','player_x[p]=255','player_y[p]=255'):
    assert forbidden not in blk, forbidden

# Frontend/bundle keeps CHOCOLATE WARP while later stages may extend the roster and keeps the requested renames.
strings=(R/'data'/'strings.inc').read_text()
assert '"FUNGII JUMP\\0"' in strings
assert '"CURVEBOMB\\0"' in strings
assert '"CHOCOLATE WARP\\0"' in strings
assert 'levelNameOffset[27]' in strings and 'levelNameX[27]' in strings
builder=(R/'tools'/'build_uze_bundle.py').read_text()
assert 'MAP_COUNT = 27' in builder and 'PREVIEW_COUNT = 27' in builder
for name in ('"FUNGII JUMP"','"CURVEBOMB"','"CHOCOLATE WARP"'):
    assert name in builder
bundle=(R/'bundle.h').read_text()
assert '#define MB_BUNDLE_MAP_COUNT          27U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      27U' in bundle
assert '#define PREVIEW_COUNT 27' in (R/'previewstream.h').read_text()

# Extra preview pushes the shared asset image through 0xb9ff; FAT state is above it.
boot=(R/'bootfs.c').read_text()
assert '#define MB_FS_STATE_ADDR 0xCC00U' in boot
assert '#define MB_CACHE_LAYOUT_ID     23U' in boot
assert '#define MB_CACHE_LAYOUT_ID     19U' in boot
assert 0xCC00 >= (0x2000 + 27*1536 + 5*512)

# Build integration and preview are present.
make=(R/'default'/'Makefile').read_text()
for token in ('MAP=23 single','PREV23.DAT','preview23.png','../data/graphics/map23/leveltiles.png'):
    assert token in make, token
assert (R/'data'/'previews'/'preview23.png').is_file()
assert (R/'default'/'PREV23.DAT').is_file()
with Image.open(R/'data'/'previews'/'preview23.png') as im:
    assert im.size==(112,112)
    uniq={im.crop((x,y,x+8,y+8)).tobytes() for y in range(0,112,8) for x in range(0,112,8)}
    assert len(uniq)<=20

# Both compile-time selectors accept MAP23.
mi=(R/'data'/'graphics'/'mapincludes.inc').read_text()
vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#elif MAP == 23' in mi and 'valid: 0..26' in mi
assert '#elif MAP == 23' in vm and 'map23/tileoffsets.inc' in vm and 'valid: 0..26' in vm

print('PASS: MAP23 CHOCOLATE WARP uses the supplied 16x640 source, two flash frames per color, SANDMAN warp anchors, instant same-color diagonal teleport, no player sink/blink, and no reserved RAM tiles')
print('PASS: stage names are FUNGII JUMP / CURVEBOMB / CHOCOLATE WARP and CHOCOLATE WARP remains intact after later roster expansion')
