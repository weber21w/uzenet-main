#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'conventional Mode23 entry wait':'WAIT r16,1345' in s,
 'kernel hsync_pulse used':'rcall hsync_pulse' in s,
 '224-line counter':'ldi  r23,RCPROAM_VM_VISIBLE_LINES' in s,
 'Mode23 pre-render wait':'281 - AUDIO_OUT_HSYNC_CYCLES' in s,
 'Mode23 post-render wait':'WAIT r19,68 - CENTER_ADJUSTMENT' in s,
 'fixed 16-byte white row':'.rept 16' in s and '.byte 0xff' in s,
 '128-pixel diagnostic renderer':'.Lrcp_render_row_128:' in s,
 'standard VSYNC handoff':'ori  ZL,SYNC_FLAG_VSYNC' in s,
 'clear OCF1A':'(1<<OCF1A)' in s,
 'old takeover loop absent':'rcproam_vm_takeover_pending' not in s,
 'manual private hsync absent':'call update_sound_rcproam' not in s,
}
fail=[]
for name,ok in checks.items():
    print(('PASS: ' if ok else 'FAIL: ')+name)
    if not ok: fail.append(name)
if fail: raise SystemExit(1)
print(f'PASS: {len(checks)} pass131 Mode23-shell checks')
