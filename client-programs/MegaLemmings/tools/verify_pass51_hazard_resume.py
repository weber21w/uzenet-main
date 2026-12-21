#!/usr/bin/env python3
"""Pass 51: stop-scroll hazard rebuild is bounded and exit-only levels skip it."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
world=(root/'world.c').read_text().replace('__attribute__((noinline)) ', '')
game=(root/'game.c').read_text().replace('__attribute__((noinline)) ', '')
hdr=(root/'world.h').read_text()
run=(root/'host'/'run_tests.sh').read_text()

def need(v,msg):
    if not v: raise SystemExit('FAIL: '+msg)

need('#define DESC_HAS_HAZARDS       0x40u' in world,'resident hazard-presence descriptor bit missing')
need('u8 World_HasHazards(void)' in world and 'u8 World_HasHazards(void);' in hdr,'hazard-presence API missing')
need('World_HasHazards() && !Link_Active()' in game,'exit-only levels still enter runtime hazard animation path')
need('#define HAZARD_PREP_MAX_ROWS       8u' in world,'incremental row cap missing')
need('#define HAZARD_PREP_EXACT_BUDGET  20u' in world,'exact-trigger transaction budget missing')
need('u8 World_PrepareHazardAnimationStep' in world,'incremental preparation API missing')
need('(void)World_PrepareHazardAnimationStep(cameraX,cameraY);' in game,'runtime still uses one-shot hazard rebuild')
after=game[game.index('void Game_AfterPublish(void)'):game.index('u16 Game_CameraX(void)')]
need('World_PrepareHazardAnimation(cameraX,cameraY)' not in after,'one-shot rebuild remains in runtime post-publish path')
need('verify_pass51_hazard_resume.py' in run,'Pass 51 verifier not wired into host suite')
print('PASS: Pass 51 skips exit-only levels and slices stop-scroll hazard rebuild across bounded post-publish fields')
