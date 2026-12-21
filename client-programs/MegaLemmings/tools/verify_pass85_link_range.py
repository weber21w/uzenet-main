#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
vid=(root/'video.c').read_text()

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)

start=vid.index('static void displaySpiRamWriteRangeSafe(')
end=vid.index('static void repairRetiredBacking', start)
wrap=vid[start:end]
need('section(".text.startup")' in wrap, 'display SPI trampoline is not kept beside LTO startup callers')
need('naked' in wrap and 'noinline' in wrap and 'used' in wrap, 'display SPI trampoline attributes incomplete')
need('__asm__ __volatile__("jmp SpiRamWriteFrom")' in wrap, 'display SPI trampoline is not a full-range tail JMP')
need('SpiRamWriteFrom(DISPLAY_BUFFER_BANK' not in vid, 'direct display SpiRamWriteFrom call can still create R_AVR_13_PCREL')
need(vid.count('displaySpiRamWriteRangeSafe(DISPLAY_BUFFER_BANK')==2, 'not all display backing writes use trampoline')
print('PASS: Pass 85 AVR LTO link-range guard')
print('  display backing calls target a nearby .text.startup trampoline')
print('  trampoline tail-jumps with full-range JMP to SpiRamWriteFrom')
