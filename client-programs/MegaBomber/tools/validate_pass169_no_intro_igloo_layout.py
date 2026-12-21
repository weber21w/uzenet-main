from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text(); e=(R/'engine.h').read_text(); l=(R/'logic.h').read_text()
m=(R/'data/graphics/map2/map.inc').read_text(); vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
for s in ('IntroBegin','DrawIntroText','THANK YOU FORUM MEMBERS','LONG LIVE UZEBOX'):
    assert s not in g+e, s
for s in (
    '#define MAP12_IGLOO1_DRAW_X 6', '#define MAP12_IGLOO1_DRAW_Y 6',
    '#define MAP12_IGLOO1_LOGIC_X 6', '#define MAP12_IGLOO1_LOGIC_Y 6',
    '#define MAP12_IGLOO2_DRAW_X 18', '#define MAP12_IGLOO2_DRAW_Y 10',
    '#define MAP12_IGLOO2_LOGIC_X 18', '#define MAP12_IGLOO2_LOGIC_Y 10',
): assert s in l, s
for s in (
    'ARENA_START_X+(2*2),  ARENA_START_Y+(1*2)',
    'ARENA_START_X+(10*2), ARENA_START_Y+(2*2)',
    'ARENA_START_X+(2*2),  ARENA_START_Y+(8*2)',
    'ARENA_START_X+(10*2), ARENA_START_Y+(9*2)',
    'ARENA_START_X+(7*2),  ARENA_START_Y+(5*2)',
): assert s in m, s
assert 'g?10:6' in vm and 'g?18:6' in vm
assert '(8U*VRAM_TILES_H)+8U' in vm
print('PASS: no MAP0 intro; IGLOO shells and crack positions match pass169 geometry')
