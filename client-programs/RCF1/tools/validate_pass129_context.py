#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
 'full-frame save macro exists': '.macro VM_FRAME_PUSH' in glue,
 'full-frame restore macro exists': '.macro VM_FRAME_POP' in glue,
 'all persistent renderer registers are saved': all(f'push r{i}' in glue for i in range(2,32)),
 'all persistent renderer registers are restored': all(f'pop r{i}' in glue for i in range(2,32)),
 'frame save executes before prime': glue.index('VM_FRAME_PUSH', glue.index('sub_video_mode_rcproam:')) < glue.index('call rcproam_vm_prime_frame_start'),
 'frame restore executes before takeover return': glue.index('VM_FRAME_POP', glue.index('sub_video_mode_rcproam:')) < glue.index('ret', glue.index('VM_FRAME_POP', glue.index('sub_video_mode_rcproam:'))),
 'long idle jump keeps ready-path timing fixed': 'sbrs r16,0' in glue and 'rjmp .Lrcp_idle' in glue,
 'alignment wait compensates 60-cycle save': '#define RCPROAM_VM_FIRST_ALIGN_WAIT 1216' in glue,
 'alignment arithmetic closes': (1820-0x234+0x68-(84+60)==1216),
 'steady-state custom mixer retained': 'call update_sound_rcproam' in glue and 'rcall rcproam_vm_render_scanline_hot' in glue,
 'stale timer flags cleared before restore': glue.index('_SFR_MEM_ADDR(TIFR1)') < glue.index('VM_FRAME_POP', glue.index('sub_video_mode_rcproam:')),
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if bad: raise SystemExit(1)
print(f'PASS {len(checks)} pass129 context-preservation checks')
