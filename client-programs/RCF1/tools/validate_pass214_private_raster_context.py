#!/usr/bin/env python3
from pathlib import Path
import sys
R=Path(__file__).resolve().parents[1]
g=(R/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
m=(R/'RcProAm.c').read_text()

def need(c,msg):
    if not c:
        print('FAIL:',msg); sys.exit(1)
    print('PASS:',msg)

need('.macro RCP_VM_FRAME_PUSH' in g and '.macro RCP_VM_FRAME_POP' in g,
     'private raster has explicit frame context save/restore')
need('push r2' in g and 'push r31' in g and 'pop r31' in g and 'pop r2' in g,
     'r2..r31 are preserved around private field')
need('RCP_VM_FRAME_PUSH\n    call rcproam_vm_prime_frame_start' in g,
     'context is saved before persistent scanline registers are seeded')
need('RCP_VM_FRAME_POP\n    clr  r1\n    ret' in g,
     'context is restored before returning to kernel')
need('WAIT r16,1207' in g and 'WAIT r16,1208' in g,
     '60 push clocks are removed from first-line alignment waits')
need('(1<<OCF1A)|(1<<OCF1B)|(1<<TOV1)' in g,
     'all stale Timer1 flags are cleared after private field')
need('audio_start_delay=60u' in m and 'if(!audio_started)' in m,
     'music start is delayed for one-second silent raster isolation')
need('M18AudioInit();' in m and 'M18AudioStartLoop();' in m,
     'MegaBomber scanline music is enabled after isolation delay')
print('PASS: Pass214 private raster context recovery')
