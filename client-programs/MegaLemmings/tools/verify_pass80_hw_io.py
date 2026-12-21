#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
main=(root/'main.c').read_text()
boot=(root/'bootstream.s').read_text()

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)

# Menu music I/O must happen after the finished SRAM frame is published and
# under the existing no-SPI reservation, not before input/draw.
loop=main.index('for(;;)')
post=main.index('displayFrameStartSpiBegin();',loop)
aud=main.index('Audio_FrameStart();',loop)
draw=main.index('Game_Draw();',loop)
publish=main.index('updateDisplay();',draw)
after=main.index('Game_AfterPublish();',loop)
need(draw < publish < post < aud < after,
     'Audio_FrameStart must run after publish inside post-publish reservation')
need(main.count('Audio_FrameStart();')==1,'unexpected second normal audio refill site')

# Partial-sector path must retry card command/token faults using a preserved LBA.
need('ldi   r24,3                  /* at most three complete CMD17 attempts */' in boot,
     'three-attempt CMD17 retry absent')
need('.Lbr_retry:' in boot and '.Lbr_retry_fail:' in boot,
     'retry labels absent')
retry=boot[boot.index('.Lbr_retry:'):boot.index('.Lbr_token_ok:')]
for r in ('r8','r9','r10','r11'):
    need(('mov   r20,'+r in retry) or ('mov   r21,'+r in retry) or
         ('mov   r22,'+r in retry) or ('mov   r23,'+r in retry),
         'preserved LBA not restored from '+r)
need('call  BL_SD_Release\n    dec   r7\n    brne  .Lbr_retry' in retry,
     'retry does not release card and decrement attempt count')

# Keep the hardware fixes from Pass79.
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
need('HUD_HCENTER_CYCLES - 10' in asm,'HUD phase fix regressed')
need('readExact(buf,152u)' in (root/'levels.c').read_text() and
     'readExact(buf,106u)' in (root/'levels.c').read_text(),
     'two-read selector cache regressed')
print('PASS: Pass 80 hardware I/O scheduling and Bootstream retry')
print('  menu/title SD music refill: after publish, under no-SPI reservation')
print('  partial CMD17: up to 3 attempts with preserved sector address')
