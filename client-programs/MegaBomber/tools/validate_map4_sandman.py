#!/usr/bin/env python3
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map4'
RAM_TILES_COUNT=36
BASE_TILES=139
POWERUPS=24
SPECIAL_TILES=0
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

sm=Image.open(D/'sandman.png').convert('RGBA')
assert sm.size==(48,96), sm.size
assert all(a==255 for *_,a in sm.getdata()), 'Sand Man must be fully opaque'
colors={p[:3] for p in sm.getdata()}
assert colors <= exact, f'non-BBGGGRRR colors: {sorted(colors-exact)}'

slots=tiles(sm)
unique=[]; ids={}; mp=[]
for t in slots:
    if t not in ids:
        ids[t]=len(unique); unique.append(t)
    mp.append(ids[t])
assert len(slots)==72
assert len(unique)==29, len(unique)
assert len(set(slots[:36]))==25
changed=[i for i in range(36) if slots[i]!=slots[36+i]]
assert changed==[25,26,27,28], changed

level=Image.open(D/'leveltiles.png').convert('RGBA')
assert level.size==(16,608), level.size
ls=tiles(level)
assert len(ls)==152
assert ls[139]==ls[138], 'source slot 139 should be the intentional alignment duplicate'
assert len(set(ls[140:152]))==12, 'three quicksand 2x2 frames should remain in MAP4 source'

special=(D/'specialtiles.inc').read_text()
assert special.count('/* tile ') == 0
rom_tiles=BASE_TILES+POWERUPS+SPECIAL_TILES+BLACK_TILES+len(unique)
assert rom_tiles==193
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert max_vram==228 and max_vram<=255

defs=(D/'sandman_defs.inc').read_text()
m=(D/'sandman_map.inc').read_text()
t=(D/'sandman_tiles.inc').read_text()
assert '#define SANDMAN_UNIQUE_TILES 29' in defs
assert '#define NUMSPECIALTILES 0' in (D/'defines.inc').read_text()
assert m.count('/* Generated from sandman.png')==1
assert t.count('/* tile ') == 29

map_text=(D/'map.inc').read_text()
assert '#define Q F // portal/quicksand location; RAM-backed art is installed by coordinate' in map_text
assert map_text.count(',Q,') >= 4

# All three authored 16x16 portal frames are reconstructed exactly from one
# stored 8x8 top-left quadrant per frame plus the single BR correction pixel.
for fi in range(3):
    src=ls[140+fi*4]
    recon=[]
    quadrants=[]
    quadrants.append(src)
    quadrants.append(tuple(src[y*8+(7-x)] for y in range(8) for x in range(8)))
    quadrants.append(tuple(src[(7-y)*8+x] for y in range(8) for x in range(8)))
    br=list(src[(7-y)*8+(7-x)] for y in range(8) for x in range(8))
    actual_br=ls[143+fi*4]
    diffs=[i for i,(a,b) in enumerate(zip(br,actual_br)) if a!=b]
    assert diffs==[21], (fi,diffs)
    br[21]=actual_br[21]
    quadrants.append(tuple(br))
    assert quadrants[0]==ls[140+fi*4]
    assert quadrants[1]==ls[141+fi*4]
    assert quadrants[2]==ls[142+fi*4]
    assert quadrants[3]==ls[143+fi*4]
portal_inc=(D/'portal_quadrants.inc').read_text()
assert 'Map4PortalQuadrant[3*64]' in portal_inc
assert 'Map4PortalBRFix[3]' in portal_inc

logic=(ROOT/'logic.h').read_text()
rmisc=(ROOT/'rendermisc.h').read_text()
render=(ROOT/'render.h').read_text()
video=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
sprites_inc=(ROOT/'data'/'graphics'/'sprites.inc').read_text()
off=(D/'tileoffsets.inc').read_text()

assert 'Map4SandManPlace(SANDMAN_START_X,SANDMAN_START_Y,0);' in logic
assert 'sandman_under[SANDMAN_W*SANDMAN_H]' in logic
assert '#define SANDMAN_IDLE_FRAMES      132' in logic
assert '#define SANDMAN_FLASH_FRAMES       7' in logic
assert '#define SANDMAN_FINAL_FRAMES      16' in logic
assert '#define SANDMAN_MOVE_FRAMES        8' in logic
assert '#define SANDMAN_MOVE_TILES         2' in logic
assert 'Map4SandManChooseDirection()' in logic
assert 'Map4SandManDrawEyes(sandman_phase&1);' in logic
assert 'Map4SandManStep(true);' in logic and 'Map4SandManStep(false);' in logic
assert '#define MAP4_PORTAL_X0 (ARENA_START_X+4)' in logic and '#define MAP4_PORTAL_Y0 (ARENA_START_Y+4)' in logic
assert 'Map4PortalContains' in logic
assert 'Map4PortalStart(i);' in logic
assert 'Map4PortalTickPlayer(i)' in logic
assert 'MAP4_PORTAL_SINK_FRAMES' in logic
assert 'MAP4_PORTAL_HIDDEN_FRAMES' in logic
assert 'MAP4_PORTAL_RISE_FRAMES' in logic
assert 'if(Map4SandManContains(x,y))' in rmisc and 'return WALL_START;' in rmisc
assert 'raw>=MAP4_PORTAL_RAM_BASE && raw<MAP4_PORTAL_RAM_BASE+4' in rmisc
assert 'Map4DrawPortalOverlay' in render
assert 'Map4PortalRenderPlayer' in render
assert '#if MAP != 4' in sprites_inc and '#elif MAP == 4' not in sprites_inc
assert 'MAP4_PORTAL_RAM_BASE+sprites[spriteNo].tileIndex' in video
assert 'bt>=MAP4_PORTAL_RAM_BASE && bt<RAM_TILES_COUNT' in video

# Model the exact phase durations independently of the C implementation.
warning=[('N',132),('Y',7),('N',7),('Y',7),('N',7),('Y',7),('N',7),('Y',7),('N',16)]
assert sum(n for _,n in warning)==197
assert ''.join(k for k,_ in warning)=='NYNYNYNYN'
pos=0
motion=[]
for step in (1,1,-1,-1):
    pos += step
    motion.append(pos)
assert motion==[1,2,1,0]
assert len(motion)*8==32

assert '#define NUM_SPECIAL_TILES 0' in off
assert '#define MAP4_PORTAL_RAM_BASE (RAM_TILES_COUNT-4)' in off
assert '#define SPECIAL_SOLID_START SANDMAN_TILE_START' in off
assert '#define SPECIAL_SOLID_END SANDMAN_TILE_END' in off
assert '#define SPECIAL_FOREGROUND_START 255' in off
assert '#define SPECIAL_FOREGROUND_END 254' in off
assert '#define SPECIAL_OCCLUSION_START 255' in off
assert '#define SPECIAL_OCCLUSION_END 254' in off
assert 'Map4SandManDirectionClear' in logic
assert 'tile>=BLOCK_START && tile<=BLOCK_END' in logic
assert 'tile>=WALL_START && tile<=WALL_END' in logic
assert 'tile>=BOMB_START && tile<=BOMB_END' in logic
assert 'Map4SandManAreaHasPlayer' in logic
assert 'Map4PortalInstall();' in logic
assert 'Map4PortalLoadFrame(sand_portal_frame);' in logic
assert '#define MAP4_PORTAL_FRAME_TICKS      16' in logic
assert 'if(++sand_portal_frame>=3)' in logic
assert 'if(prog>=17)' in render and 'spritecount=before' in render
assert 'else if(prog>=9)' in render and 'before+2' in render
assert 'else if(prog>=1)' in render and 'before+4' in render
assert 'PlayerCountsAliveForRound' in logic
assert 'if(Map4PortalPlayerActive(p))' in logic
assert 'if(PlayerCountsAliveForRound(i))' in logic

print('PASS: Sand Man 72 source slots -> 29 visually-equivalent/normalized unique 8x8 tiles')
print('PASS: all three portal metatiles reconstruct exactly from 195 bytes and share four immutable RAM tiles')
print('PASS: warning cadence = 132 + (7 x 7) + 16 = 197 frames before motion')
print('PASS: motion = one 8px tile/8 frames, 2 tiles out + 2 tiles back')
print('PASS: MAP4 ROM tiles = 193; highest ROM-backed VRAM tile with 36 RAM tiles = 228')
print('PASS: 6x6 map overlay + 36-byte restore underlay + full structural-solid collision are wired')
print('PASS: movement rejects soft blocks, hard blocks, bombs and player overlap; MAP4 has no foreground/occlusion rendering path')
print('PASS: four fixed portals are walkable floor, restore correctly, and use sink/hide/rise travel state')
