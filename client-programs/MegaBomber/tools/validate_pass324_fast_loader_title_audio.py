#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
boot=(r/'bootfs.c').read_text()
intro=(r/'intro_main.c').read_text()
mk=(r/'default/Makefile.intro').read_text()
need=lambda ok,msg: (_ for _ in ()).throw(SystemExit('FAIL: '+msg)) if not ok else None
need('MB_INTRO_FAST_SECTORS_PER_STEP 128U' in boot and 'MB_INTRO_SAFE_SECTORS_PER_STEP 16U' in boot,'fast/safe loader budgets missing')
need('intro_load_fast' in boot and 'BootFsIntroLoadRestart' in boot and 'BootFsIntroLoadProblem' in boot,'fast failure fallback missing')
need('MB4COM8!' in boot and 'MB4MNU8!' in boot and 'MB4GAM8!' in boot,'end-of-region integrity markers are not checked')
need('FrontendVsyncCallback' in intro and 'SetUserPostVsyncCallback(FrontendVsyncCallback)' in intro and '#define LOADER_RENDER_LINES' in intro and 'loader_vsync_phase<LOADER_VISIBLE_FIELDS' in intro and 'LOADER_CYCLE_FIELDS' in intro,'loading raster is not VSync-driven')
need('MbAdpcmInit(INTRO_CACHE_ALL,0U)' in intro and 'StartSong(TITLE_SONG_OFFSET)' in intro,'BASE title music is not initialized from resident cache')
need('MbAdpcmTriggerSfx(MB_SFX_CURSOR' in intro,'BASE cursor SFX missing')
need('intro_soundMixerSpiRamAdpcm4.o' in mk and 'intro_adpcm4_audio.o' in mk and 'INTRO_AUDIO_HSYNC = 224' in mk,'BASE ADPCM mixer objects/timing missing')
print('PASS: fast verified BASE loader + conservative retry + resident title music/cursor SFX')
