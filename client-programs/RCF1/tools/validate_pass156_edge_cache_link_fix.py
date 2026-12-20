#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
render=(root/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
glue=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
mix=(root/'scanlineMixer/soundMixerSpiRamAdpcm4Vram.s').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
c=(root/'rcproam_spivram_mode.c').read_text()
checks=[]
def ck(n,x): checks.append((n,bool(x)))
ck('removed stale edge symbol from renderer', 'rcproam_vm_edge_pixels' not in render)
ck('removed stale edge symbol from glue', 'rcproam_vm_edge_pixels' not in glue)
ck('removed stale edge symbol from mixer externs', '.extern rcproam_vm_edge_pixels' not in mix)
ck('no edge storage declaration', 'rcproam_vm_edge_pixels' not in h and 'rcproam_vm_edge_pixels' not in c)
ck('legacy prime keeps cycle-neutral replacement', 'clr  r6\n    clr  r7\n    nop\n    nop\n    nop\n    nop\n    nop' in render)
ck('direct edge loads remain active', '.Lrcp_edge0_rom:' in glue and '.Lrcp_edge1_rom:' in glue)
for n,x in checks: print(('PASS' if x else 'FAIL')+': '+n)
if not all(x for _,x in checks): raise SystemExit(1)
print(f'PASS156: {len(checks)} edge-cache link checks passed')
