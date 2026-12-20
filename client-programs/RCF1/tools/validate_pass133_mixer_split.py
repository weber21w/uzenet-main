#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
stock=(root/'scanlineMixer/soundMixerSpiRamAdpcm4Stock.s').read_text()
rcp=(root/'scanlineMixer/soundMixerSpiRamAdpcm4Vram.s').read_text()
glue=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'stock pass240 object linked':'soundMixerSpiRamAdpcm4Stock.o' in mk,
 'private vram mixer object linked':'soundMixerSpiRamAdpcm4Vram.o' in mk,
 'stock source exports update_sound':'.global update_sound\n' in stock and 'update_sound:\n' in stock,
 'stock source retains original open seek':'SEEK_POST_OPEN' in stock and 'READ_ACTUAL' in stock,
 'stock source retains exact six-register ABI':all(x in stock[stock.index('update_sound:'):stock.index('#include "generated/spiram_adpcm4_music_lut.inc"')] for x in ['push r16','push r17','push r18','push r19','push r20','push r21']),
 'stock owns LUTs':'#include "generated/spiram_adpcm4_music_lut.inc"' in stock,
 'stock exposes shared staged bytes':'.global spiram_adpcm_spi_fetch0' in stock and '.global spiram_adpcm_spi_fetch1' in stock,
 'private mixer exports only RCProAm ABI':'.global update_sound_rcproam' in rcp and '.global update_sound\n' not in rcp,
 'private mixer imports stock LUTs':'.extern spiram_adpcm4_music_lut' in rcp and '#include "generated/spiram_adpcm4_music_lut.inc"' not in rcp,
 'private mixer imports staged bytes':'.extern spiram_adpcm_spi_fetch0' in rcp and '.extern spiram_adpcm_spi_fetch1' in rcp,
 'private mixer retains same-line finish':'RCPROAM_FINISH_PAIR' in rcp and 'RCPROAM_VRAM_BEGIN' in rcp,
 'pass132 compensation removed':'1345 - 60' not in glue and 'WAIT r16,1345' in glue,
 'Mode23 pre wait restored':'281 - AUDIO_OUT_HSYNC_CYCLES' in glue,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if bad: sys.exit(1)
print(f'PASS {len(checks)} pass133 mixer-split checks')
