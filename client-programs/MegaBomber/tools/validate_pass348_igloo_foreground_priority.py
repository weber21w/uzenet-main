#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
R=Path(__file__).resolve().parents[1]
KEY=(228,0,255)

# RING OF FIRE is not a foreground stage.
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert 'Map10OverlayRingFire' not in vm
assert 'Map10RingSubTileAddr' not in vm
assert 'Map10MaskRingFire' not in vm
assert 'ring_fire_active' not in vm

# IGLOO keeps explicit editable BG + foreground art. PASS367: the foreground
# source is igloo_fg.png (RGBA, alpha>0 = foreground), and every opaque pixel
# must equal the BG art.
d2=R/'data/graphics/map2'
bg2=Image.open(d2/'igloo_bg.png').convert('RGB')
fg2=Image.open(d2/'igloo_fg.png').convert('RGBA')
assert bg2.size==(48,48) and fg2.size==(48,48)
for y in range(48):
    for x in range(48):
        p=fg2.getpixel((x,y))
        assert p[3]==0 or p[:3]==bg2.getpixel((x,y))
inc2=(d2/'foreground.inc').read_text()
assert 'const char ForegroundMask[] PROGMEM' in inc2 and 'IglooFgMaskIndex[36]' in inc2
rg=(R/'tools/rebuild_graphics.py').read_text()
assert 'MAP2 / IGLOO ARENA' in rg and 'special[8 + rel] = igtiles[n]' in rg
assert 'fgi = Image.open(d / "igloo_fg.png").convert("RGBA")' in rg

# SOUTH POLE keeps its own, separate artwork but uses the same pink-key source
# convention and the same runtime foreground priority.
d27=R/'data/graphics/map27'
bg27=Image.open(d27/'igloo_bg.png').convert('RGB')
fg27=Image.open(d27/'foreground.png').convert('RGB')
assert bg27.size==(48,64) and fg27.size==(48,64)
# An obsolete igloo_fg.png can remain in an overlaid development tree, but it
# must not participate in the current source/build graph.  Fresh pass archives
# contain only foreground.png.
for y in range(64):
    for x in range(48):
        p=fg27.getpixel((x,y))
        assert p==KEY or p==bg27.getpixel((x,y))
extra=(R/'tools/rebuild_extra_maps.py').read_text()
assert 'igloo_fg.png' not in extra
assert "GFX/'map27'/'foreground.png'" in extra
assert 'Generated from foreground.png' in (d27/'foreground.inc').read_text().splitlines()[0]

# Both igloo stages: ordinary sprites/fire/bombs first, keyed foreground next,
# airborne thrown bombs last.
render=(R/'render.h').read_text()
rm=(R/'rendermisc.h').read_text()
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in render
assert 'Thrown bombs intentionally remain above the keyed aligned foreground' in render
assert '#elif MAP == 9 || MAP == 27' in rm and 'sprites[si].flags|=SPR_FRONT_LAYER;' in rm
assert 'Foreground stages use the same priority rule' in vm
assert '#if MAP == 2 || MAP == 9 || MAP == 27\n        for(;;)' in vm
assert 'Map1OverlayAlignedForeground(foreground_prepared_end);' in vm
assert 'Map27OverlayAlignedForeground(foreground_prepared_end);' in vm

# Bomb pickup is blocked anywhere under either pyramid, while the carry/throw
# branch remains before the guard so an already-carried bomb can still be thrown.
logic=(R/'logic.h').read_text()
assert 'static inline bool Map12UnderIgloo' in logic
assert 'static inline bool Map27UnderIgloo' in logic
pos_throw=logic.index('if(carried != 255){')
pos_guard=logic.index('if(Map12UnderIgloo(mb_pl[p].x,mb_pl[p].y))')
pos_loop=logic.index('for(u8 i=0;i<MAX_BOMBS;i++){',pos_guard)
assert pos_throw < pos_guard < pos_loop
assert 'if(Map27UnderIgloo(mb_pl[p].x,mb_pl[p].y))' in logic
bot=(R/'bot.h').read_text()
assert 'if(Map12UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))' in bot
assert 'if(Map27UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))' in bot

mk=(R/'default/Makefile').read_text()
assert 'map27/igloo_fg.png' not in mk
assert '../data/graphics/map2/igloo_bg.png ../data/graphics/map2/igloo_fg.png' in mk
assert '../data/graphics/map27/igloo_bg.png ../data/graphics/map27/foreground.png' in mk
assert 'validate_pass348_igloo_foreground_priority.py' in mk
print('PASS: RING OF FIRE is foreground-free; IGLOO and SOUTH POLE keep separate keyed foreground PNGs, share thrown-bomb-over-foreground priority, and forbid glove pickup beneath either pyramid')
