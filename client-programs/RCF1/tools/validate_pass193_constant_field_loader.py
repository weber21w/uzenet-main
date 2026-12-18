#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
loader=(root/'audio/m18_audio_loader.c').read_text()
main=(root/'RcProAm.c').read_text()
mk=(root/'default/Makefile').read_text()
assert 'SetRenderingParameters(FIRST_RENDER_LINE,M18_LOADING_LINES)' not in loader
assert 'm18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;' in loader
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in loader
# Handoff must no longer reconfigure the render window.
handoff=main[main.index('Pass193 keeps render_lines_count'):main.index('for(;;){', main.index('Pass193 keeps render_lines_count'))]
assert 'SetRenderingParameters' not in handoff
assert 'M18BootFsSharedSpiIdle();' in main
assert 'M18BootFsSpiRamEarlySetup();' in main
assert ('M18_LOADING_RASTER ?= 1' in mk or ('M18_LOADING_RASTER ?= 0' in mk and 'M18_STORAGE_PRELOAD=1 M18_LOADING_RASTER=1' in mk))
print('PASS193 constant-field loader validation: PASS')
