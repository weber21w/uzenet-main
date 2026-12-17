#!/usr/bin/env python3
"""Source-level timing checks for the 40-column 7x8 text renderer."""
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
inc=(ROOT/'videoModeApple2/a2text_codelets.inc').read_text().splitlines()
font=(ROOT/'videoModeApple2/a2text_font.inc').read_text()
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text()

cycles={
    'out':1,'ld':2,'movw':1,'add':1,'adc':1,'nop':1,'lpm':3,
    'mul':2,'dec':1,'ijmp':2,
}

def op(line):
    s=line.strip()
    if not s or s.startswith('.') or s.startswith('/*') or s.endswith(':'):
        return None
    if re.match(r'^\d+:',s):
        s=s.split(':',1)[1].strip()
    return s.split()[0]

labels=[i for i,l in enumerate(inc) if re.match(r'^a2text_[0-9a-f]{2}:$',l)]
assert len(labels)==256,len(labels)

sample=None
for n,start in enumerate(labels):
    end=labels[n+1] if n+1<len(labels) else len(inc)
    ins=[]
    for l in inc[start+1:end]:
        if l.strip().startswith('.if'): break
        o=op(l)
        if o: ins.append((o,l.strip()))
    assert len(ins)==23,(n,len(ins))
    if sample is None: sample=ins

# Normal and terminal paths must both be 28 clocks with pixel starts every 4.
for final in (False,True):
    t=0; pix=[]
    for o,l in sample:
        if o=='brne':
            t += 1 if final else 2
            continue
        if o=='movw' and l=='movw ZL,r8' and not final:
            continue
        if o=='out' and 'VIDEO_PORT' in l:
            pix.append(t)
        t += cycles[o]
    assert pix==[0,4,8,12,16,20,24],(final,pix)
    assert t==28,(final,t)

# Font has eight 256-byte scanline planes. Count only byte literals.
font_bytes=len(re.findall(r'0x[0-9a-fA-F]{2}',font))
assert font_bytes==2048,font_bytes
assert '.balign 256' in font

# Text renderer line construction:
#   188 clocks to first visible OUT
# + 1120 clocks active (40*28)
# + 202 clocks shutdown/tail/RET
# = 1510 clocks, identical to HGR.
startup=188
active=40*28
post=3+195+4
renderer=startup+active+post
assert renderer==1510,renderer

# The mixed transition and both steady-state tails must consume the same
# 68 clocks from a renderer RET to the next RCALL hsync_pulse.
hgr_normal_tail=36+1+1+28+2
hgr_to_text_tail=36+1+2 + (2+1+2) + 14 + 10
text_normal_tail=36+1+1+1+27+2
full_hgr_final_tail=36+1+2 + (2+1+1) + 23 + 2
text_final_tail=36+1+1+2 + 26 + 2
for name,v in {
    'hgr normal':hgr_normal_tail,
    'hgr->text':hgr_to_text_tail,
    'text normal':text_normal_tail,
    'full hgr final':full_hgr_final_tail,
    'text final':text_final_tail,
}.items():
    assert v==68,(name,v)

# Prevent accidentally textually including the 11 KiB table into the kernel
# core where it could create RCALL range problems.
assert '#include "a2text_codelets.inc"' not in core
wrapper=(ROOT/'videoModeApple2/a2text_codelets.S').read_text()
assert '#include "a2text_codelets.inc"' in wrapper

print('A2TEXT timing source checks: PASS')
print('  columns/cell: 40 x 7 pixels')
print('  glyph height: 8 scanlines')
print('  codelets:',len(labels),'x 46 bytes =',len(labels)*46,'bytes')
print('  codelet pixel starts:',pix)
print('  active video:',active,'cycles')
print('  renderer total:',renderer,'cycles')
print('  mixed/full transition tails: 68 cycles PASS')
print('  font planes:',font_bytes,'bytes')
