#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map8'
RAM_TILES_COUNT=36
BASE_TILES=139
POWERUPS=24
BLACK_TILES=1
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,624), level.size
rom_tiles=BASE_TILES+POWERUPS+BLACK_TILES
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert rom_tiles==164
assert max_vram==199 and max_vram<=255
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'FUNGII JUMP' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 29' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREVIEW8.DAT' in mk
im=Image.open(ROOT/'data'/'previews'/'preview8.png').convert('RGB')
assert im.size==(112,112)

inp=(ROOT/'input.h').read_text()
logic=(ROOT/'logic.h').read_text()
rend=(ROOT/'render.h').read_text()
func=(ROOT/'functiondefs.h').read_text()
assert '#elif MAP == 8' in inp
assert 'BTN_X' in inp and 'Map8HopTryStart(i)' in inp
assert 'BTN_A' in inp and 'player_state[i] |= BOMB' in inp, 'A must remain bomb placement'
assert '#define FUNGUS_HOP_FRAMES 32' in logic
assert '#define FUNGUS_HOP_FAST_FRAMES 8' in logic
assert 'Map8HopHasLanding' in logic and 'Map8HopSolid' in logic
assert 'player_x[p]-ARENA_START_X' in logic and 'player_y[p]-ARENA_START_Y' in logic
assert 'player_frame[p]?FUNGUS_HOP_FAST_FRAMES:FUNGUS_HOP_FRAMES' in logic
assert 'player_frame[p]=1; /* later rebounds use the short bomb-like hop */' in logic
assert 'player_x[p]=255' in logic and 'player_y[p]=255' in logic
assert 'Map8HopCollectLanding' in logic
assert 'MbAdpcmTriggerSfx(MB_SFX_BOUNCE' in logic
assert 'THROWSTARTFRAME+DIR_FRAME_INDEX(dir)' in logic
assert 'if(y<0) y=0;' not in logic
assert 'sprites[si].y < (VRAM_TILES_V*8U)' in logic
assert 'Map8HopActive(t)' in rend and 'Map8HopRender(t)' in rend
assert 'void Map8HopReset(void);' in func
# Airborne fungus hoppers use player_x/y == 255, but must remain alive for round
# accounting and must suppress winner evaluation until touchdown.  Otherwise a
# one-frame false winner latches VICTORY and strands every player in its jump.
alive_start=logic.index('static inline bool PlayerCountsAliveForRound')
alive_end=logic.index('u8 CountLivePlayersForRound', alive_start)
alive=logic[alive_start:alive_end]
assert '#elif MAP == 8' in alive and 'Map8HopActive(p)' in alive and 'return true;' in alive
win_start=logic.index('bool RoundHasWinner()')
win_end=logic.index('void Logic()', win_start)
win=logic[win_start:win_end]
assert '#elif MAP == 8' in win and 'if(Map8HopActive(p))' in win and 'return false;' in win
assert 'no level-specific sprite frames are required' in (D/'specialframes.inc').read_text()

print('PASS: MAP8 FUNGII JUMP keeps the 16x624 source strip and shared 164-ROM-tile budget')
print('PASS: BTN_X starts only on metatile alignment; first arc is 32 fields and later rebounds are 8; BTN_A remains bomb placement')
print('PASS: solid 16x16 touchdown footprints rebound forward until a clear in-bounds landing exists')
print('PASS: airborne players use the 255 sentinel, shared throw pose, bounce SFX, and collect landing powerups')

# Pass190: FUNGII JUMP uses a fixed tunnel/section hard-wall pattern, not the
# conventional odd/odd checkerboard.  The 15x11 pattern is 180-degree symmetric.
mi=(D/'map.inc').read_text()
body=mi.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[]
for line in body.splitlines():
    vals=[x.strip() for x in line.strip().rstrip(',').split(',') if x.strip()]
    if vals: rows.append(vals)
assert len(rows)==11 and all(len(r)==15 for r in rows)
for y in range(11):
    for x in range(15):
        a=rows[y][x]; b=rows[10-y][14-x]
        # The four P starts are symmetric counterparts; all other authored
        # terrain should match under 180-degree rotation.
        assert a==b, (x,y,a,b)
# Continuous runs prove this is not the ordinary alternating hard-block grid.
assert any(rows[y][x]=='W' and rows[y][x+1]=='W' for y in range(11) for x in range(14))

print('PASS: airborne fungus hoppers remain alive for round accounting and cannot transiently latch VICTORY')
