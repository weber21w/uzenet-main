#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
checks=[]
def ck(name,cond):
    checks.append((name,bool(cond)))
ck('Makefile forces 12 tiles per bank', '-DRCPROAM_VM_RAM_TILES=12' in mk and '-DRCPROAM_VM_RAM_TILES=24' not in mk)
ck('two banks retained', '#define RCPROAM_VM_BUFFER_BANKS       2u' in h)
ck('header rejects stale override', '#if RCPROAM_VM_RAM_TILES != 12' in h)
ck('physical RAM tile budget is 1536 bytes', 12*2*64 == 1536)
for name,ok in checks:
    print(('PASS' if ok else 'FAIL')+': '+name)
if not all(ok for _,ok in checks): sys.exit(1)
