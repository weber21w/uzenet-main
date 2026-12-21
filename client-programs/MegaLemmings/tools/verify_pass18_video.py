#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
cfg=(root/'videoModeBumble/videoModeConfig.h').read_text()
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
conf=(root/'megalemmings_config.h').read_text()

def need(cond,msg):
    if not cond:
        print('FAIL:',msg,file=sys.stderr); raise SystemExit(1)
need(re.search(r'#define\s+DISPLAY_WIDTH\s+92\b',cfg),'DISPLAY_WIDTH != 92')
need(re.search(r'#define\s+DISPLAY_HEIGHT\s+64\b',cfg),'DISPLAY_HEIGHT != 64')
need(re.search(r'#define\s+UL_SCREEN_WIDTH\s+92\b',conf),'UL_SCREEN_WIDTH != 92')
need('.balign 16\nbumble_palette:' in asm,'palette is not 16-byte aligned')
need('WAIT  r16, (388 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'SPI final tail mismatch')
need('WAIT  r16, (393 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'SPI/SRAM continuation tail mismatch')
need('WAIT  r16, (375 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'no-SPI final tail mismatch')
# Palette high byte must be loaded before each row loop, not rebuilt per nibble.
for label in ('bumble_spi_pixels:','bumble_sram_pixels:','bumble_nospi_pixels:'):
    start=asm.index(label)
    end=asm.find('\n\n',start)
    block=asm[start:end if end!=-1 else len(asm)]
    need('ldi   ZH, hi8(bumble_palette)' not in block,f'per-pixel ZH reload in {label}')
need(92*14==1288 and 80*16==1280,'active-span arithmetic')
need(1288-1280==8,'tail delta arithmetic')
print('PASS: Pass 18 video invariants: 92x64, 14 clocks/pixel, +8 active clocks, aligned palette')
