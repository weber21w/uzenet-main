#!/usr/bin/env python3
"""Structural regression checks for Pass 48 scroll-safe hazard animation."""
from pathlib import Path

root=Path(__file__).resolve().parents[1]
world=(root/'world.c').read_text().replace('__attribute__((noinline)) ', '')
game=(root/'game.c').read_text()
hdr=(root/'world.h').read_text()

def need(cond,msg):
    if not cond:
        raise SystemExit('FAIL: '+msg)

need('u16 World_PrepareHazardAnimation(u16 cameraX,u16 cameraY);' in hdr,
     'hazard preparation API again accepts framebuffer scratch')
fn=world[world.index('u8 World_PrepareHazardAnimationStep'):world.index('static u8 framebufferPixel')]
need('displayBuffer' not in fn and 'scratch' not in fn,
     'hazard preparation again touches framebuffer scratch')
need('spiRead(UL_WORLD_TRIGGER_BANK,base,pair,2u);' in fn,
     'row-at-a-time two-byte trigger scan missing')
need('cameraX==hazardLastCameraX && cameraY==hazardLastCameraY' in game,
     'camera movement no longer defers hazard rebuild')
prep=game.index('(void)World_PrepareHazardAnimationStep(cameraX,cameraY);')
last=game.index('hazardLastCameraX=cameraX;',prep)
need(last>prep,'camera-stability state updated before preparation decision')
print('PASS: Pass 48 hazard preparation is framebuffer-safe and deferred during camera motion')
