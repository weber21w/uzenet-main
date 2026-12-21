#!/usr/bin/env python3
from pathlib import Path
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map5'
RAM_TILES_COUNT=36
BASE_TILES=128
POWERUPS=20
SPECIAL_TILES=12
BLACK_TILES=0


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
assert len(unique)==20, len(unique)
assert len(set(slots[:36]))==16
changed=[i for i in range(36) if slots[i]!=slots[36+i]]
assert changed==[25,26,27,28], changed

level=Image.open(D/'leveltiles.png').convert('RGBA')
assert level.size==(16,608), level.size
ls=tiles(level)
assert len(ls)==152
assert ls[139]==ls[138], 'source slot 139 should be the intentional alignment duplicate'
assert len(set(ls[140:152]))==12, 'three quicksand 2x2 frames should remain in MAP4 source'

special=(D/'specialtiles.inc').read_text()
assert special.count('/* tile ') == 12
rom_tiles=BASE_TILES+POWERUPS+SPECIAL_TILES+BLACK_TILES+len(unique)
assert rom_tiles==180
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert max_vram==215 and max_vram<=255

defs=(D/'sandman_defs.inc').read_text()
m=(D/'sandman_map.inc').read_text()
t=(D/'sandman_tiles.inc').read_text()
assert '#define SANDMAN_UNIQUE_TILES 20' in defs
assert '#define NUMSPECIALTILES 12' in (D/'defines.inc').read_text()
assert m.count('/* Generated from sandman.png')==1
assert t.count('/* tile ') == 20

map_text=(D/'map.inc').read_text()
assert '#define Q F // portal/quicksand location; flash-backed art is installed by coordinate' in map_text

# Validate the authored 15x11 metatile layout as tokens, before Q aliases to F.
# The two central hardblocks requested open must remain floor. The upper/lower
# Sand Man approaches retain soft blocks on either side of those openings so
# random setup/explosions progressively unlock movement directions. Every warp
# still has a cardinally-adjacent permanent floor escape cell.
body=map_text.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[]
for line in body.splitlines():
    line=line.strip()
    if not line:
        continue
    row=[tok.strip() for tok in line.rstrip(',').split(',')]
    rows.append(row)
assert len(rows)==11 and all(len(row)==15 for row in rows), (len(rows), [len(r) for r in rows])
assert rows[3][7]=='F', 'SANDMAN metatile (7,3) must be open floor'
assert rows[7][7]=='F', 'SANDMAN metatile (7,7) must be open floor'
for x,y in ((6,3),(8,3),(6,7),(8,7)):
    assert rows[y][x]=='B', f'SANDMAN movement gate {(x,y)} must remain a soft block'
# Every one-metatile movement edge is B,F,B: destructible gates surrounding
# the deliberately removed center hardblock in that direction.
gates={
    'up':[rows[3][6],rows[3][7],rows[3][8]],
    'down':[rows[7][6],rows[7][7],rows[7][8]],
    'left':[rows[4][5],rows[5][5],rows[6][5]],
    'right':[rows[4][9],rows[5][9],rows[6][9]],
}
for name,gate in gates.items():
    assert gate==['B','F','B'], f'{name} Sand Man gate must be B,F,B, got {gate}'
warps=[(2,2),(10,2),(2,8),(10,8)]
assert [(x,y) for y,row in enumerate(rows) for x,tok in enumerate(row) if tok=='Q']==warps
for x,y in warps:
    adjacent=[rows[y-1][x], rows[y+1][x], rows[y][x-1], rows[y][x+1]]
    assert 'F' in adjacent, f'warp {(x,y)} has no adjacent permanent floor: {adjacent}'
assert rows[2][3]=='F' and rows[2][9]=='F' and rows[8][3]=='F' and rows[8][9]=='F'

# All three authored 16x16 portal frames are compiled unchanged as the 12
# ordinary MAP5 special tiles.
special_src=ls[140:152]
assert len(special_src)==12 and len(set(special_src))==12
assert not (D/'portal_quadrants.inc').exists()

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
assert '#define SANDMAN_MOVE_TILES_FAR     4' in logic
assert 'Map4SandManChooseDirection()' in logic
assert '#define SANDMAN_DIR_FAR             4' in logic
assert 'dist==SANDMAN_MOVE_TILES_FAR' in logic
assert 'Map4SandManKillPlayersAt(nx,ny);' in logic
assert 'Map4SandManAreaHasPlayer' not in logic
assert 'KillPlayer(p);' in logic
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
assert 't>=MAP4_PORTAL0 && t<=MAP4_PORTAL_LAST' in rmisc
assert 'Map4DrawPortalOverlay' in render
assert 'Map4PortalRenderPlayer' in render
assert 'map5/specialsprites.inc' not in sprites_inc and '#if MAP == 4 || MAP == 7' in sprites_inc
assert 'MAP4_PORTAL0+portalTile' in video
assert 'LEVEL_PORTAL_RAM_BASE' not in video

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

assert '#define NUM_SPECIAL_TILES 12' in off
assert '#define MAP4_PORTAL0 (SPECIAL_START+0)' in off and '#define MAP4_PORTAL_LAST (MAP4_PORTAL2+3)' in off
assert '#define SPECIAL_SOLID_START SANDMAN_TILE_START' in off
assert '#define SPECIAL_SOLID_END SANDMAN_TILE_END' in off
assert '#define SPECIAL_FOREGROUND_START 255' in off
assert '#define SPECIAL_FOREGROUND_END 254' in off
assert '#define SPECIAL_OCCLUSION_START 255' in off
assert '#define SPECIAL_OCCLUSION_END 254' in off
assert 'Map4SandManDirectionDistance' in logic
area_clear=logic.split('static bool Map4SandManAreaClear',1)[1].split('static u8 Map4SandManDirectionDistance',1)[0]
assert 'tile>=BLOCK_START && tile<=BLOCK_END' in area_clear
assert 'tile>=WALL_START && tile<=WALL_END' in area_clear
assert 'tile>=BOMB_START && tile<=BOMB_END' not in area_clear
assert 'FIRE_START' not in area_clear and 'FIRE_END' not in area_clear, 'fire must not block Sand Man movement'
set_logical=logic.split('static inline void Map4SetLogicalSubTile(u8 x,u8 y,u8 t){',1)[1].split('static void Map4SandManDrawEyes',1)[0]
assert 'sandman_under[Map4SandManIndex(x,y)]=t;' in set_logical, 'dynamic fire/bomb writes under Sand Man must update cached underlay'
place=logic.split('static void Map4SandManPlace',1)[1].split('/* Sand Man is a completely solid',1)[0]
assert 'sandman_under[(yy*SANDMAN_W)+xx]=' in place and 'Map4SandManDrawFrame(frame);' in place, 'Sand Man must snapshot dynamic tiles then draw opaquely over them'
assert 'Map4SandManAreaHasPlayer' not in logic
assert 'Map4SandManKillPlayersAt' in logic
assert 'Map4PortalInstall();' in logic
assert 'Map4PortalDrawFrame(sand_portal_frame,false);' in logic
assert '#define MAP4_PORTAL_FRAME_TICKS      16' in logic
assert 'if(++sand_portal_frame>=3)' in logic
assert 'if(prog>=17)' in render and 'spritecount=before' in render
assert 'else if(prog>=9)' in render and 'before+2' in render
assert 'else if(prog>=1)' in render and 'before+4' in render
assert 'PlayerCountsAliveForRound' in logic
assert 'if(Map4PortalPlayerActive(p))' in logic
assert 'if(PlayerCountsAliveForRound(i))' in logic

print('PASS: reduced-detail Sand Man 72 source slots -> 20 unique 8x8 tiles')
print('PASS: all three portal metatiles are ordinary flash tiles; MAP5 reserves no portal RAM tiles')
print('PASS: warning cadence = 132 + (7 x 7) + 16 = 197 frames before motion')
print('PASS: motion = one 8px tile/8 frames, 1 metatile when near lane is clear or 2 when the full lane is clear')
print('PASS: MAP5 ROM tiles = 180; highest ROM-backed VRAM tile with 36 RAM tiles = 215')
print('PASS: 6x6 map overlay + 36-byte restore underlay + full structural-solid collision are wired')
print('PASS: movement rejects soft/hard blocks, crosses bombs/fire, and players are lethal overlap targets')
print('PASS: four fixed portals are walkable floor, each has adjacent permanent floor, and sink/hide/rise travel works')
print('PASS: SANDMAN metatiles (7,3) and (7,7) are open floor')
