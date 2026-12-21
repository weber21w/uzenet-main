#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
game=(root/'game.c').read_text().replace('__attribute__((noinline)) ', '')
main=(root/'main.c').read_text()

def need(v,msg):
    if not v: raise SystemExit('FAIL: '+msg)

draw=game[game.index('void Game_Draw(void)'):game.index('void Game_AfterPublish(void)')]
after=game[game.index('void Game_AfterPublish(void)'):game.index('u16 Game_CameraX(void)')]
need('World_PrepareHazardAnimation' not in draw,'hazard rebuild still occurs before normal draw')
need('(void)World_PrepareHazardAnimationStep(cameraX,cameraY);' in after,
     'hazard rebuild was not moved post-publish')
need('cameraX==hazardLastCameraX && cameraY==hazardLastCameraY' in after,
     'stable-camera gate missing post-publish')
need('(physicsPhase&PHYS_PHASE_MASK)!=(UL_PHYSICS_DIV-1u)' in after,
     'non-physics-field gate missing post-publish')
post=main[main.index('        updateDisplay();'):main.index('        if(Game_SelectorLoadPending())')]
need('displayFrameStartSpiBegin();' in post and 'Game_AfterPublish();' in post and
     'displayFrameStartSpiEnd();' in post and
     post.index('displayFrameStartSpiBegin();') < post.index('Game_AfterPublish();') < post.index('displayFrameStartSpiEnd();'),
     'Game_AfterPublish is not protected by post-publish SPI reservation')
print('PASS: Pass 49 hazard rebuild occurs only in protected post-publish phase')
