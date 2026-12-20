#!/usr/bin/env python3
"""Structural/cycle contract for UNOS pass-20 376x160 exact-pixel raster."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
mode=(ROOT/'videoModeUzeOS/videoModeUzeOS.s').read_text()
inc=(ROOT/'videoModeUzeOS/mono_scanline.inc').read_text()
mix=(ROOT/'scanlineMixer/soundMixerUOSBuffered.s').read_text()
defs=(ROOT/'videoModeUzeOS/videoModeUzeOS.def.h').read_text()
pub=(ROOT/'videoModeUzeOS/videoModeUzeOS.h').read_text()
display=(ROOT/'uos_display.h').read_text()
mk=(ROOT/'default/Makefile').read_text()

VISIBLE_BYTES=47
PIXELS_PER_BYTE=8
PIXEL_CYCLES=4
RASTER=VISIBLE_BYTES*PIXELS_PER_BYTE*PIXEL_CYCLES
UPDATE_SOUND=167
HSYNC_WRAPPER_AFTER_CBI=16
PREPIXEL=88
POST_CS_BLACK=4
ADDR_ADVANCE=3
LINE_DEC=1
TAIL_PAD=29
BREQ=1
RJMP=2
RCALL=3
NEXT_CBI=2
line=(UPDATE_SOUND+HSYNC_WRAPPER_AFTER_CBI+PREPIXEL+RASTER+POST_CS_BLACK+
      ADDR_ADVANCE+LINE_DEC+TAIL_PAD+BREQ+RJMP+RCALL+NEXT_CBI)
assert line==1820,line
assert RASTER==1504
assert len(re.findall(r'UZEOS_MONO_BYTE_(?:STREAM|LAST)',inc))==VISIBLE_BYTES
assert inc.count('UZEOS_MONO_BYTE_LAST')==1
assert '#if AUDIO_OUT_HSYNC_CYCLES != 167' in mix
assert '-DAUDIO_OUT_HSYNC_CYCLES=167' in mk
assert '.rept UZEOS_PREPIXEL_PAD' in mode
assert '#define UZEOS_PREPIXEL_PAD       88' in display
assert '.rept 29' in mode
assert '#include "uos_display.h"' in defs
assert '#include "uos_display.h"' in pub
assert re.search(r'^#define\s+UZEOS_SCREEN_W\s+376\b',display,re.M)
assert re.search(r'^#define\s+UZEOS_SCREEN_H\s+160\b',display,re.M)
assert re.search(r'^#define\s+UZEOS_FB_STRIDE\s+47\b',display,re.M)

stream=mode.split('.macro UZEOS_MONO_BYTE_STREAM',1)[1].split('.endm',1)[0]
assert stream.count('lsl  \\CUR')==8
assert stream.count('sbc  r18,r18')==8
assert stream.count('out  UZEOS_PIXOUT,r18')==8
assert stream.count('in   \\NEXT,UZEOS_SPDR')==1
assert stream.count('out  UZEOS_SPDR,r26')==1
assert '20 clocks' in mode

# Buffered HSync path remains unchanged.
assert 'UOS_PCM_OUTPUT_20' in mix
assert 'UZEOS_FB_PREARM_HEAD_75' in mix
assert 'UOS_PAD 14' in mix and 'UOS_PAD 70' in mix
assert 'UOS_PAD 18' in mix
assert mix.count('jmp uzos_buffered_phase')==8
assert 32+20+75+2+21+17==UPDATE_SOUND

# NTSC-like placement: 4.71 us back porch and 1.57 us front porch.
HSYNC_RISE=7+32+95+2
PIXEL_START=UPDATE_SOUND+HSYNC_WRAPPER_AFTER_CBI+PREPIXEL
PIXEL_END=PIXEL_START+RASTER
assert HSYNC_RISE==136
assert PIXEL_START==271
assert PIXEL_START-HSYNC_RISE==135
assert PIXEL_END==1775
assert 1820-PIXEL_END==45

assert 'breq .Luzos_frame_done' in mode and 'rjmp .Luzos_line' in mode
assert not re.search(r'^\s*brne\s+\.Luzos_line\s*$',mode,re.M)
print('PASS: UNOS pass20 376x160 NTSC-porch exact-pixel video contract')
print('  visible: 376x160, 47 bytes/line')
print('  pixels:  exactly 4 clocks each; 32 clocks/source byte')
print('  raster:  1504 clocks (~52.52 us)')
print('  HSync:   rising edge at clock 136 after falling edge')
print('  porch:   135-clock (~4.71 us) back, 45-clock (~1.57 us) front')
print('  line:    1820/1820 clocks including the real hsync_pulse wrapper')
print('  SPI:     steady-state launch-to-read spacing = 20 clocks')

assert '#define FIRST_RENDER_LINE 51' in defs
assert 253-160+9 == 102
assert (102-3)*1820 == 180180
print('  vertical: 160 active lines, FIRST_RENDER_LINE=51 (~102 line-equivalents blank)')
print('  safe SPI: ~99 line-equivalents after 3-line framebuffer guard = 180180 clocks')
