#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
intro=(r/'intro_main.c').read_text()
mk=(r/'default/Makefile').read_text()
need=lambda ok,msg: (_ for _ in ()).throw(SystemExit('FAIL: '+msg)) if not ok else None
need('#define LOADER_VISIBLE_FIELDS 15U' in intro,'loader visible interval is not 15 fields (~1/4 second)')
need('#define LOADER_CYCLE_FIELDS 60U' in intro,'loader cadence is not a 60-field (~1 second) cycle')
need('(loader_vsync_phase<LOADER_VISIBLE_FIELDS)?LOADER_RENDER_LINES:0U' in intro,'loader raster does not use the visible duty window')
need('loader_vsync_phase++;' in intro and 'if(loader_vsync_phase>=LOADER_CYCLE_FIELDS) loader_vsync_phase=0U;' in intro,'loader cadence counter does not wrap once per cycle')
need('loader_vsync_phase^=1U' not in intro,'obsolete every-other-field loader blink returned')
need('loader_vsync_phase=0U;' in intro,'loader cadence does not start at the visible phase')
need('python3 ../tools/validate_pass335_loader_duty_cycle.py' in mk,'pass335 validator is not in validate-adpcm4')
print('PASS: cold loader shows 15 fields and blanks 45 fields per 60-field cycle (~1/4 s on, ~3/4 s off)')
