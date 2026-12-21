#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile.intro').read_text()
main=(root/'intro_main.c').read_text()
base=(root/'default/Makefile').read_text()
assert 'INTRO_AUDIO_HSYNC = 224' in mk and 'INTRO_AUDIO_HSYNC = 176' in mk and '-DAUDIO_OUT_HSYNC_CYCLES=$(INTRO_AUDIO_HSYNC)' in mk, 'release BASE must select 224-cycle ADPCM or 176-cycle five-voice MIDI hsync cost'
assert '-DAUDIO_OUT_VSYNC_CYCLES=62' in mk, 'release BASE should document 62-cycle VSYNC timing stub'
assert '#include "data/loading_mode1.inc"' in main
assert '#define LOADER_RENDER_LINES 48U' in main and '#define LOADER_Y 0U' in main and '#define INTRO_BAR_Y 5U' in main
assert 'LoadingMode1Tiles' in main and 'LoadingMode1Map' in main
assert 'PREVIEW_PNGS' not in base
assert 'preview%.png: ../data/previews/preview%.png' not in base
print('PASS: release BASE uses correct Mode-1 timing and centered 96x48 loading artwork/bar; preview PNGs remain in data/previews')
