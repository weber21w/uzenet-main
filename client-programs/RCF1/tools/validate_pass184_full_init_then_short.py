#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'audio/m18_audio_loader.c').read_text()
start=s.index('uint8_t M18AudioLoadBegin(void)')
end=s.index('uint8_t M18AudioLoadStep(void)', start)
b=s[start:end]
required=[
    'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);',
    'm18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;',
    'm18_loading_raster=1u;',
    'ClearVsyncFlag();\n    WaitVsync(1);',
    'if(!M18BootFsInit())',
    'm18_audio_spi_banks=M18BootFsSpiRamBanks();',
    'if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)',
    'm18_loading_lines=M18_LOADING_LINES;'
]
for x in required:
    assert x in b,x
# Full raster is selected before BootFs; shortening must happen after BootFs and
# the bank-count acceptance test.
assert b.index('m18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;') < b.index('if(!M18BootFsInit())')
assert b.index('if(!M18BootFsInit())') < b.index('m18_audio_spi_banks=M18BootFsSpiRamBanks();')
assert b.index('if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)') < b.index('m18_loading_lines=M18_LOADING_LINES;')
# Do not shorten the kernel trigger window after storage initialization; only
# the internal SPI-free Mode-18 loading line count changes.
after=b[b.index('if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)'):]
assert 'SetRenderingParameters(FIRST_RENDER_LINE,M18_LOADING_LINES)' not in after
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0)' not in b
assert 'M18_LOADING_LINES ?= 8' in (r/'default/Makefile').read_text()
print('PASS: Bootlib and SPI-RAM initialize under a full 192-line field; short loading begins only afterward')
