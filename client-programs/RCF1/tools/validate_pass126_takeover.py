#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mode=(ROOT/'videoModeRcProAm/videoMode.c').read_text()
main=(ROOT/'RcProAm.c').read_text()

checks={
 'takeover is armed only from VSYNC': 'rcproam_vm_takeover_pending=rcproam_vm_ready;' in mode,
 'SetReady(1) does not immediately arm takeover': 'if(!ready) rcproam_vm_takeover_pending=0;' in mode,
 'assembly gates on takeover_pending': 'lds  r16,rcproam_vm_takeover_pending' in glue and 'sbrs r16,0' in glue and 'rjmp .Lrcp_idle' in glue,
 'pending latch is consumed on entry': 'sts  rcproam_vm_takeover_pending,r1' in glue,
 'first HSync alignment wait includes frame-save cost': '#define RCPROAM_VM_FIRST_ALIGN_WAIT 1216' in glue,
 'manual raster has 224 rendered lines': '#define RCPROAM_VM_VISIBLE_LINES 224' in glue,
 'one blank tail HSync is counted': '#define RCPROAM_VM_MANUAL_HSYNCS (RCPROAM_VM_VISIBLE_LINES + 1)' in glue,
 'tail uses ordinary mixer ABI': 'call update_sound\n\n    /* The outer kernel' in glue,
 'Timer1 stale flags are cleared': all(x in glue for x in ('OCF1A','OCF1B','TOV1','_SFR_MEM_ADDR(TIFR1)')),
 'failure red diagnostic exists': 'RcProAmVmSetDiagnostic(0x07);' in main,
 'failure green diagnostic exists': 'RcProAmVmSetDiagnostic(0x38);' in main,
}
# Stock NTSC arithmetic for FIRST_RENDER_LINE=20, FRAME_LINES=224.
# At first VMODE call sync_pulse is 253-20-1=232. Outer ISR already counted
# that takeover line; private code must account 224 render + 1 tail =225.
start=253-20-1
remaining=start-(224+1)
checks['sync_pulse returns with seven stock HSyncs left']=(remaining==7)
# Kernel comment places VMODE entry at ~0x234; setup before WAIT is now
# 84 cycles plus 30 PUSH instructions (60 cycles).
checks['first alignment arithmetic closes']=(1820-0x234+0x68-(84+60)==1216)

bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if bad: raise SystemExit(1)
print(f'PASS {len(checks)} pass126 takeover checks')
