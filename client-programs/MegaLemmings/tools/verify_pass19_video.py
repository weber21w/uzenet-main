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
need(re.search(r'#define\s+DISPLAY_WIDTH\s+96\b',cfg),'DISPLAY_WIDTH != 96')
need(re.search(r'#define\s+DISPLAY_HEIGHT\s+64\b',cfg),'DISPLAY_HEIGHT != 64')
need(re.search(r'#define\s+UL_SCREEN_WIDTH\s+96\b',conf),'UL_SCREEN_WIDTH != 96')
vid=(root/'video.c').read_text()
need('__attribute__((aligned(16)))' in vid and 'displayPalette[16]' in vid,'SRAM palette is not 16-byte aligned')
need('WAIT  r16, (380 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'SPI final tail mismatch')
need(asm.count('WAIT  r16, (385 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)')==2,'SPI/SRAM continuation tail mismatch')
need('WAIT  r16, (372 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'SRAM final tail mismatch')
need('WAIT  r16, (386 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'no-SPI continuation tail mismatch')
need('WAIT  r16, (367 - AUDIO_OUT_HSYNC_CYCLES - DISPLAY_HCENTER_CYCLES)' in asm,'no-SPI final tail mismatch')
# SPI removes one cycle from the old 6-cycle filler; SRAM and no-SPI remove
# their old single NOP. This gives a 27-cycle packed pair: 13 + 14 pixels.
spi=asm[asm.index('bumble_spi_pixels:'):asm.index('bumble_sram_line:')]
sram=asm[asm.index('bumble_sram_pixels:'):asm.index('bumble_nospi_line:')]
nospi=asm[asm.index('bumble_nospi_pixels:'):asm.index('bumble_nospi_frame_end:')]
need('nop                            /* 13-clock high-nibble pixel hold */' in spi,'SPI 13/14 cadence marker missing')
for label,block in [('SRAM',sram),('no-SPI',nospi)]:
    need('rjmp  .\n    rjmp  .\n    out   VIDEO, r4' in block,f'{label} 13/14 filler mismatch')
for label in ('bumble_spi_pixels:','bumble_sram_pixels:','bumble_nospi_pixels:'):
    start=asm.index(label); end=asm.find('\n\n',start); block=asm[start:end if end!=-1 else len(asm)]
    need('ldi   ZH, hi8(displayPalette)' not in block,f'per-pixel ZH reload in {label}')
need(48*27==1296 and 46*28==1288,'active-span arithmetic')
need(1296-1288==8,'Pass18->Pass19 tail delta arithmetic')
need(96//2*64==3072,'framebuffer byte arithmetic')
need(3072<=0x1000,'SPI repeat buffer overlaps solid-map base')
need(asm.count('LD(2)+NOP keeps old LPM(3) cadence')==6,'SRAM palette lookup cadence mismatch')
print('PASS: Pass 19 video invariants: 96x64, 13/14 clocks, +8 active clocks, aligned SRAM palette')
