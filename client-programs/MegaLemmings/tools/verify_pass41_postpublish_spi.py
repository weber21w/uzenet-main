#!/usr/bin/env python3
from pathlib import Path

root=Path(__file__).resolve().parents[1]
main=(root/'main.c').read_text()
video=(root/'video.c').read_text()
asm=(root/'videoModeBumble'/'videoModeBumblecore.s').read_text()

anchor="        Game_Draw();\n        updateDisplay();\n\n        /* Game_AfterPublish()"
assert anchor in main, 'post-publish guard must begin after updateDisplay'
begin=main.index('        displayFrameStartSpiBegin();', main.index('Game_Draw();'))
after=main.index('        Game_AfterPublish();', begin)
end=main.index('        displayFrameStartSpiEnd();', after)
load=main.index('        if(Game_WorldLoadPending()){', end)
assert begin < after < end < load

# The video core must latch reservation once and route it to the no-SPI SRAM path.
assert 'lds   r24, displaySpiReserved' in asm
assert 'tst   r24\n    breq  bumble_dispatch_normal' in asm
assert 'rjmp  bumble_nospi_line' in asm

# A held reservation on an already-consumed/repeat field must not falsely count
# another newly-presented frame.
assert 'bumble_nospi_not_new:' in asm
assert 'WAIT  r16, 9' in asm

# Fast handoff remains a flag-only operation: no waits/copies inserted around physics.
bs=video[video.index('void displayFrameStartSpiBegin'):video.index('void displayFrameStartSpiEnd')]
assert 'displaySpiReserved = 1;' in bs
assert 'GetVsyncCounter' not in bs and 'SpiRam' not in bs

print('PASS: Pass 41 post-publish SPI guard forces overlapping fields to stable SRAM scanout')
