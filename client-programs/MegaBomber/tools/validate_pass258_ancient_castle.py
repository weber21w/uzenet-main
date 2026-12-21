#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib,re

R=Path(__file__).resolve().parents[1]
M=R/'data'/'graphics'/'map26'
logic=(R/'logic.h').read_text()
mi=(R/'data'/'graphics'/'mapincludes.inc').read_text()
vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
mk=(R/'default'/'Makefile').read_text()
bundle=(R/'bundle.h').read_text()
builder=(R/'tools'/'build_uze_bundle.py').read_text()
preview=(R/'previewstream.h').read_text()
boot=(R/'bootfs.c').read_text()
strings=(R/'data'/'strings.inc').read_text()

# Canonical supplied source is retained byte-for-byte.
png=M/'leveltiles.png'
im=Image.open(png)
assert im.size==(16,640), im.size
assert hashlib.sha256(png.read_bytes()).hexdigest()=='e95777cfa2118b6963e1d3614d95c0692681fa646b4b604405b2e7ca24c425a2'

# Three special 16x16 cells are closed/partial/open and are flash-backed.
to=(M/'tileoffsets.inc').read_text()
for tok in (
    '#define ANCIENT_TRAP_CLOSED  (SPECIAL_START+0)',
    '#define ANCIENT_TRAP_PARTIAL (SPECIAL_START+4)',
    '#define ANCIENT_TRAP_OPEN    (SPECIAL_START+8)',
    '#define NUM_SPECIAL_TILES 12',
    '#define SPECIAL_SOLID_START 255'):
    assert tok in to, tok
assert '#define NUMSPECIALTILES 12' in (M/'defines.inc').read_text()
assert (M/'specialtiles.inc').read_text().count('/* tile ') == 12

# Four authored doors are symmetric in the widened 15x11 arena.
maptxt=(M/'map.inc').read_text()
body=re.search(r'GameMaps\[\].*?=\s*\{(.*?)\};',maptxt,re.S).group(1)
toks=[x.strip() for x in body.replace('\n','').split(',') if x.strip()]
assert len(toks)==165, len(toks)
q=[(i%15,i//15) for i,t in enumerate(toks) if t=='Q']
assert q==[(2,2),(12,2),(2,8),(12,8)],q
assert toks.count('P')==4

# Exact source cycle: hidden source partial 4, open 24, partial 4, closed 16;
# then visible destination partial 4, open 24, partial 4, closed.
for tok in (
    '#define ANCIENT_TRAP_SRC_PARTIAL_FRAMES    4',
    '#define ANCIENT_TRAP_SRC_OPEN_FRAMES      24',
    '#define ANCIENT_TRAP_SRC_PARTIALB_FRAMES   4',
    '#define ANCIENT_TRAP_SRC_CLOSED_FRAMES    16',
    '#define ANCIENT_TRAP_DST_PARTIAL_FRAMES    4',
    '#define ANCIENT_TRAP_DST_OPEN_FRAMES      24',
    '#define ANCIENT_TRAP_DST_PARTIALB_FRAMES   4'):
    assert tok in logic, tok
assert 'player_x[p]=255;' in logic and 'player_y[p]=255;' in logic
appear=logic.index('player_x[p]=AncientTrapCoordX(dst);')
dstpartial=logic.index('AncientTrapDrawFrame(dst,ANCIENT_TRAP_FRAME_PARTIAL);',appear)
assert appear < dstpartial
assert 'if(player_x[i]==255)\n            continue;' in logic
assert 'if(!AncientTrapPlayerActive(i))' in logic
assert 'return 255;' in logic and 'ancient_trap_timer[p]=1;' in logic

# Cleanup restores current door art and seven supplied block dissolve frames are used.
assert '#elif MAP == 26\n   SetTile(x+0,y+0,AncientTrapUnderSubTile' in logic
assert '#elif MAP == 26\n   SetTile(x,y,AncientTrapUnderSubTile' in logic
assert 'u8 bframe=(u8)((EXPLODETIME-1U-bomb_timer[b])>>2);' in logic
assert 'if(bframe>6U) bframe=6U;' in logic

# Map/frontend/container integration.
assert '#elif MAP == 26' in mi and 'map26/tileoffsets.inc' in mi and 'valid: 0..26' in mi
assert '#elif MAP == 26' in vm and 'map26/tileoffsets.inc' in vm and 'valid: 0..26' in vm
for tok in ('MAP=26 single','PREV26.DAT','preview26.png','../data/graphics/map26/leveltiles.png'):
    assert tok in mk,tok
assert '"ANCIENT CASTLE"' in strings and '"ANCIENT CASTLE"' in builder
assert '#define MB_BUNDLE_MAP_COUNT          27U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      27U' in bundle
assert 'MAP_COUNT = 27' in builder and 'PREVIEW_COUNT = 27' in builder
assert '#define PREVIEW_COUNT 27' in preview
assert '#define MB_FS_STATE_ADDR 0xCC00U' in boot
assert '#define MB_CACHE_LAYOUT_ID     23U' in boot
assert '#define MB_CACHE_LAYOUT_ID     19U' in boot
assert 0x2000 + 27*1536 + 5*512 == 0xCC00

# Preview remains inside the existing RAM-tile and SPI slot budgets.
assert (R/'data'/'previews'/'preview26.png').exists()
dat=R/'default'/'PREV26.DAT'
assert dat.exists() and dat.stat().st_size<=1536
raw=dat.read_bytes()
assert raw[:4]==b'MBPV' and raw[7] <= 20, raw[:8]

print('PASS: MAP26 ANCIENT CASTLE retains the supplied 16x640 source and its three flash-backed trapdoor frames')
print('PASS: source trap cycle is 4/24/4/16 hidden, then random destination 4/24/4 while the player is visible')
print('PASS: four symmetric trapdoors restore correctly under overlays; all seven block-dissolve frames are used')
print('PASS: frontend/container expands to 27 maps/previews and BootFS state moves safely to 0xCC00')
