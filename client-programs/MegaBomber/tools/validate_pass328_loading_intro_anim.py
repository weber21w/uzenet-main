#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
r=Path(__file__).resolve().parents[1]
intro=(r/'intro_main.c').read_text()
mk=(r/'default/Makefile.intro').read_text()
inc=(r/'data/intro_anim.inc').read_text()
need=lambda ok,msg: (_ for _ in ()).throw(SystemExit('FAIL: '+msg)) if not ok else None
need(Image.open(r/'data/graphics/intro_bomb.png').size==(16,48),'bomb strip changed size')
need(Image.open(r/'data/graphics/intro_fall.png').size==(49,24),'fall strip changed size')
need(Image.open(r/'data/graphics/intro_jump.png').size==(40,24),'jump/surprise strip changed size')
need('INTRO_ANIM_FRAME_COUNT' in inc and 'INTRO_ANIM_TILE_COUNT' in inc,'generated intro asset counts missing')
need('INTRO_ANIM_RENDER_LINES 80U' in intro and 'FRONTEND_PHASE_INTRO' in intro,'intro raster/state missing')
need('FrontendVsyncCallback' in intro and 'IntroAnimDraw(intro_anim_frame)' in intro,'intro is not VSync-driven')
need('BootFsIntroLoadStep()' in intro and 'if(!load_done)' in intro,'loader is not advancing during intro')
need('if(intro_anim_done)' in intro and 'if(load_done) break' in intro,'intro/load completion arbitration missing')
need('else if(load_done)' in intro and 'WaitVsync(1)' in intro,'fast-complete loader does not allow intro to finish')
need('loader_screen_active' in intro and 'if(loader_screen_active) LoaderBarPaint' in intro,'progress is not deferred while intro tiles are active')
need('../data/intro_anim.inc:' in mk and '../tools/build_intro_anim.py' in mk,'intro animation build dependency missing')
print('PASS: VSync-driven Uzebox/Bomber intro overlaps cold preload and hands off to progress/title')
