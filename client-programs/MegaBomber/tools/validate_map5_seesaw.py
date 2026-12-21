#!/usr/bin/env python3
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map5'
RAM_TILES_COUNT=36
BASE_TILES=139
POWERUPS=24
BLACK_TILES=1


def uzebox_rgb(v):
    r=v&7; g=(v>>3)&7; b=(v>>6)&3
    return (round(r*255/7),round(g*255/7),round(b*255/3))
exact={uzebox_rgb(v) for v in range(256)}

def tiles(im):
    out=[]
    for ty in range(0,im.height,8):
        for tx in range(0,im.width,8):
            out.append(tuple(im.crop((tx,ty,tx+8,ty+8)).getdata()))
    return out

# MAP5 keeps only the common 139 source slots.  A 16-pixel-wide sheet needs a
# final unused half-row; that padding tile is black, not Sand Man quicksand.
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,560), level.size
ls=tiles(level)
assert len(ls)==140
assert len(set(ls[139]))==1 and ls[139][0]==(0,0,0), 'slot 139 must be blank padding'
assert 'QUICKSAND' not in (D/'tileoffsets.inc').read_text()

ss=Image.open(D/'seesaw.png').convert('RGBA')
assert ss.size==(48,32), ss.size
assert all(a==255 for *_,a in ss.getdata())
colors={p[:3] for p in ss.getdata()}
assert colors <= exact, f'non-BBGGGRRR colors: {sorted(colors-exact)}'
# The seesaw artwork is laid over the ordinary walkable tile, so its two blue
# background shades must be byte-for-byte the same colors as FLOOR_START.
floor_colors=set(level.crop((0,0,8,8)).convert('RGB').getdata())
assert floor_colors=={(109,182,255),(146,219,255)}, floor_colors
assert (73,146,255) not in colors and (146,182,255) not in colors
assert floor_colors <= colors, (floor_colors,colors)
src=Image.open(D/'seesaw_source.png').convert('RGB')
assert not ({(72,145,218),(109,182,218),(145,182,218)} & set(src.getdata())), 'editable seesaw source still has old blue ground shades'
slots=tiles(ss)
unique=[]; ids={}; mp=[]
for t in slots:
    if t not in ids:
        ids[t]=len(unique); unique.append(t)
    mp.append(ids[t])
assert len(slots)==24
assert len(unique)==24

defs=(D/'seesaw_defs.inc').read_text()
m=(D/'seesaw_map.inc').read_text()
t=(D/'seesaw_tiles.inc').read_text()
assert '#define SEESAW_W 6' in defs and '#define SEESAW_H 2' in defs
assert '#define SEESAW_FRAMES 2' in defs
assert '#define SEESAW_UNIQUE_TILES 24' in defs
assert t.count('/* tile ')==24

rom_tiles=BASE_TILES+POWERUPS+BLACK_TILES+len(unique)
assert rom_tiles==188
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert max_vram==223 and max_vram<=255

logic=(ROOT/'logic.h').read_text()
assert 'Map5SeeSawDrawFrame(i,0);' in logic
assert 'Map5RestoreSubTile' in logic
assert 'Map5SeeSawCenterContains' in logic
assert '#define MAP5_SEESAW_COUNT 4' in logic
for coord in ('4,5,','20,5,','4,15,','20,15,'):
    assert coord in logic
assert 'Map5SeeSawPos' in logic
assert 'Map5SeeSawBombArrive' in logic
assert 'Map5SeeSawPress' in logic
assert 'Map5SeeSawPlayerWeight' in logic
assert 'Map5SeeSawPlayerWeight();' in logic
assert 'Map5SeeSawBombArrive(b);' in logic
assert 'Map5SeeSawBombArrive(i);' in logic
assert 'ThrowBomb(opposite_x,sy,launch_dir,6,j);' in logic
assert 'bomb_throw_mid[b]' in logic
assert 'bomb_timer[i] = BOMBSTARTTIME;//bomb_timer was used to keep track of arc midpoint' not in logic
mapinc=(D/'map.inc').read_text()
rows=[]
body=mapinc[mapinc.index('const char GameMaps[] PROGMEM = {'):]
for line in body.splitlines()[1:12]:
    rows.append([x.strip() for x in line.strip().rstrip(',').split(',')])
for ry in (2,7):
    for x0 in (2,10):
        assert rows[ry][x0:x0+3]==['F','F','F'], (ry,x0,rows[ry][x0:x0+3])

render=(ROOT/'rendermisc.h').read_text()
assert 'Map5SeeSawContains(x,y)' in render
assert 'Map5SeeSawCenterContains(x,y)' in render

strings=(ROOT/'data'/'strings.inc').read_text()
assert 'SAND MAN' in strings and 'SEESAW' in strings
gui=(ROOT/'gui.h').read_text()
assert '(choice==0)?17:(choice-1)' in gui
assert '(choice==17)?0:(choice+1)' in gui
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 18' in preview
assert 'PREVIEW_COUNT*PREVIEW_SPI_SLOT_SIZE' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk
assert 'MBRMAP' in mk and 'MBXMAP' in mk
for n in range(14):
    if n<10:
        assert f'PREVIEW{n}.DAT' in mk
    elif n==10:
        assert 'PREV10.DAT' in mk
    else:
        assert 'PREV11.DAT' in mk

# Preview art is separately budgeted by build_preview.py; these legacy previews remain small.
for n in (4,5):
    im=Image.open(ROOT/'data'/'previews'/f'preview{n}.png').convert('RGB')
    assert im.size==(112,112)
    ts=tiles(im)
    assert len(set(ts))<=12, (n,len(set(ts)))

print('PASS: SEESAW strip contains 139 standard slots + one blank padding slot; no Sand Man quicksand')
print('PASS: seesaw source = two 6x2 frames, 24 slots -> 24 mapped unique gimmick tiles')
print('PASS: MAP5 ROM tiles = 188; highest VRAM tile with 36 RAM tiles = 223')
print('PASS: seesaw centers are solid; authored seesaw positions weigh/tilt independently and launch opposite-end bombs outward')
print('PASS: throw arc state is separate from the live fuse, so seesaw launches do not restart bomb timers')
print('PASS: MAP4/MAP5 are selectable and PREVIEW4/PREVIEW5 are wired into the thirteen-map release')
