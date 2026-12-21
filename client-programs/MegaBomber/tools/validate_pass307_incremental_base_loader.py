#!/usr/bin/env python3
"""Validate pass307 incremental BASE loading, intermediate cleanup, and loading art."""
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]

def need(c,m):
    if not c: raise SystemExit('FAIL: '+m)

boot=(R/'bootfs.c').read_text()
booth=(R/'bootfs.h').read_text()
intro=(R/'intro_main.c').read_text()
mk=(R/'default/Makefile').read_text()

need('MB_INTRO_FAST_SECTORS_PER_STEP 128U' in boot and 'MB_INTRO_SAFE_SECTORS_PER_STEP 16U' in boot,'BASE loader fast/safe burst sizes missing')
need('u8 BootFsIntroLoadBegin(void)' in boot and 'u8 BootFsIntroLoadStep(void)' in boot,'incremental BASE loader functions missing')
need('MB_INTRO_LOAD_BUSY' in booth and 'MB_INTRO_LOAD_DONE' in booth and 'MB_INTRO_LOAD_ERROR' in booth,'incremental load status ABI missing')
need('BootFsIntroLoadBegin()' in intro and 'BootFsIntroLoadStep()' in intro and 'WaitVsync(1)' in intro,'intro does not yield a frame between loader steps')
need('BootFsIntroLoadAll' not in boot and 'BootFsIntroLoadAll' not in intro,'old blocking preload path remains')
need('MB_AUDIO_COMMON_BYTES+(u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES' in boot,'incremental EX loader no longer covers all resident audio')
need('bundle_assets_ready=1' in boot,'incremental loader does not mark common cache ready')
need('rm -f MBINTRO.UZE' in mk and 'rm -f MB4INTRO.UZE' in mk,'intermediate BASE UZEs are not cleaned after final packaging')
img=Image.open(R/'data/graphics/loading.png')
need(img.width>0 and img.height>0,'loading.png is missing or unreadable')
print('PASS: BASE loader uses 128-sector fast bursts with 16-sector conservative fallback')
print('PASS: final release packaging removes temporary MBINTRO.UZE / MB4INTRO.UZE')
print(f'PASS: loading.png is present and readable at {img.width}x{img.height}; current dimensions are validated by later loader passes')
