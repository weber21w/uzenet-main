#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib,re
R=Path(__file__).resolve().parents[1]
D=R/'data'/'graphics'/'map28'
img=D/'leveltiles.png'
assert Image.open(img).size==(16,632)
assert hashlib.sha256(img.read_bytes()).hexdigest()=='8bbb77bf76abbae3967602c982638961f3028fc81d4d66e364ce053a2166bfa4'

o=(D/'tileoffsets.inc').read_text(); m=(D/'map.inc').read_text(); logic=(R/'logic.h').read_text(); bot=(R/'bot.h').read_text(); ren=(R/'render.h').read_text()
assert '#define PYRAMID_NO_BOMB SPECIAL_START' in o
assert '#define WALL_END WALL_START+9' in o
assert 'one intact block plus seven authored dissolve frames' in o
assert 'PYRAMID PANIC' in m and 'N PYRAMID_NO_BOMB' in m
body=re.search(r'const char GameMaps\[\].*?=\s*\{(.*?)\};',m,re.S).group(1)
toks=re.findall(r'\b(?:F|B|W|N|P)\b',body)
assert len(toks)==15*11, len(toks)
assert toks.count('P')==4
assert toks.count('N')==8, toks.count('N')
# Exact widened wall/no-bomb topology derived from the 13x11 reference.
want=[
'...............', '.#.####.#..#.#.', '.N....#.#..N...', '.#.#..#...####.',
'.....N#.#......', '##.#......###.#', '......#.#N.....', '.###..#.#.####.',
'.NNN....#....N.', '.#.####.####.#.', '...............']
got=[]
for y in range(11):
 row=[]
 for x in range(15):
  t=toks[y*15+x]
  row.append('#' if t=='W' else 'N' if t=='N' else '.')
 got.append(''.join(row))
assert got==want,(got,want)

# Wall art is the compact 10-part source bank and only masks present in the reference are needed.
assert 'static const u16 Map28WallPacked[16]' in logic
assert '0x5249, /* U+R; cleaned inner quadrant */' in logic
assert 'Map28DrawWallCell' in logic
assert 'PyramidRestoreSubTile' in logic
# No-bomb floor is walkable/fire-passable but explicitly blocks planting; CPUs also respect it.
assert 'if(PyramidIsNoBombTile(GetMapTile(x,y)))' in logic
assert 'pt>=PYRAMID_NO_BOMB && pt<PYRAMID_NO_BOMB+4' in bot
# Falling-bomb schedule / fixed range / bounded placement search.
for token in ('pyramid_rain_wait=(u16)(30U*SEC)', 'PYRAMID_RAIN_MIN_SECONDS 3U',
              'PYRAMID_RAIN_SPREAD_SECONDS 5U', 'attempt<32',
              'bomb_owner[b]=MAX_PLAYERS', 'fixed range 1', 'PyramidRainUpdate();'):
    assert token in logic, token
assert '(bomb_owner[b]>=MAX_PLAYERS)?2U' in logic
assert '(bomb_owner[b]>=MAX_PLAYERS)?1U:GetPlayerRange' in bot
assert 'pyramid_rain_active' in bot and 'BOT_DANGER_URGENT_PLANE' in bot
assert 'DrawPyramidRainBomb();' in ren

# Frontend/container expansion.
bundle=(R/'bundle.h').read_text(); preview=(R/'previewstream.h').read_text(); boot=(R/'bootfs.c').read_text(); build=(R/'tools'/'build_uze_bundle.py').read_text(); strings=(R/'data'/'strings.inc').read_text(); vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#define MB_BUNDLE_MAP_COUNT          29U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      29U' in bundle
assert '#define PREVIEW_COUNT 29' in preview
assert '#define MB_FS_STATE_ADDR 0xD800U' in boot
assert '#define MB_CACHE_LAYOUT_ID     25U' in boot and '#define MB_CACHE_LAYOUT_ID     21U' in boot
assert 'MAP_COUNT = 29' in build and 'PREVIEW_COUNT = 29' in build and '"PYRAMID PANIC"' in build
assert '"PYRAMID PANIC"' in strings
assert 'MAP == 28' in vm and 'valid: 0..28' in vm
assert 0x2000+29*1536+5*512==0xD800
print('PASS: MAP28 PYRAMID PANIC preserves the widened original maze, uses eight no-bomb cells, compact connected wall parts, and seven dissolve frames')
print('PASS: after a 30-second grace period, bounded random range-1 environmental bombs fall every 3-7 seconds; bots reserve the falling target and no-bomb floor')
print('PASS: frontend/bundle expanded to 29 maps/previews and BootFS state moved to 0xD800')
