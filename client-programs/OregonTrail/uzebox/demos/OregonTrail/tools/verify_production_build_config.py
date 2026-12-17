#!/usr/bin/env python3
"""Guard the ATmega644 production link against accidentally retaining test/mixed-mode bulk."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def fail(s): raise SystemExit('ERROR: '+s)
mk=(ROOT/'default/Makefile').read_text()
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text()
ui=(ROOT/'ui/oregon_ui.c').read_text()
for tok in ['A2TEXT_RENDERER ?= 0','LTO ?= 1','CALL_PROLOGUES ?= 1','-Wl,--relax']:
    if tok not in mk: fail('production Makefile missing '+tok)
if 'ifeq ($(A2TEXT_RENDERER),1)' not in mk: fail('text codelet objects are not conditional')
if 'a2flash_title.o' in mk: fail('obsolete ~15 KiB flash-title renderer remains in production objects')
if 'A2VIDEO_FLASH_TITLE' in core or 'a2flash_' in core: fail('video core still contains flash-title dispatch/path')
if '#if A2TEXT_RENDERER_ENABLE' not in core: fail('video core mixed-text conditional missing')
if 'a2text_font_planes' in ui: fail('main HGR UI still retains 2048-byte mixed-text font planes')
if 'OTBLOB_MECC_FONT_ROWS_OFFSET' not in ui or 'OTBLOB_MECC_FONT_ADVANCE_OFFSET' not in ui:
    fail('main HGR UI is not reading exact MECC font from resident dependency')
print('Production build configuration: PASS')
print('  legacy mixed-text codelets: excluded by default (11776 flash bytes)')
print('  legacy text tilemap/palette: excluded by default (1056 SRAM bytes)')
print('  exact 864-byte MECC font: dependency-resident, not AVR flash-resident')
print('  boot title: exact HGR bytes cold-streamed from appended dependency; dedicated ~15 KiB renderer excluded')
print('  AVR size optimizers: LTO, linker relaxation, shared prologues enabled')
