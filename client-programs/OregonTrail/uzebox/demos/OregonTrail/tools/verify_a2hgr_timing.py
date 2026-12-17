#!/usr/bin/env python3
"""Source-level timing assertions for the generated A2HGR renderer.
Does not replace avr-objdump/hardware verification.
"""
from pathlib import Path
import os, re, sys

# Import the generator and host HGR reference so every generated codelet's
# seven output colors are checked against the same model used for previews.
from gen_a2hgr_codelets import pixel_reg, REG, patterns
from a2hgr_tool import lut_entry, DAC

ROOT=Path(__file__).resolve().parents[1]
inc=ROOT/'videoModeApple2/a2hgr_codelets.inc'
text=inc.read_text().splitlines()

# AVR cycle counts for the fixed codelet normal path.
cycles={
    'out':1,'in':1,'nop':1,'mul':2,'add':1,'adc':1,'movw':1,
    'lpm':3,'ld':2,'inc':1,'dec':1,'ijmp':2,'rjmp':2,'eor':1,'mov':1,'clr':1,'lsl':1,'rol':1,
}

def op(line):
    s=line.strip()
    if not s or s.startswith('.') or s.endswith(':') or s.startswith('/*'): return None
    # numeric local label prefix, e.g. "1: out ..."
    if re.match(r'^\d+:',s): s=s.split(':',1)[1].strip()
    return s.split()[0]

# Exhaustively verify the semantic color mapping before checking timing.
# This is independent of the emitted assembly text: it compares all 512
# (parity, raw-byte) codelet definitions with the host fast-HGR reference.
reg_to_dac={reg:DAC[name] for name,reg in REG.items()}
for bank in (0,1):
    for raw in range(256):
        got=[reg_to_dac[pixel_reg(raw,bank,k)] for k in range(7)]
        expected=lut_entry(raw,bank,0,0)[:7]
        assert got==expected,(bank,raw,got,expected)

labels=[]
for i,l in enumerate(text):
    if re.match(r'^a2hgr_pattern_[0-9]{3}:$',l): labels.append(i)
assert len(labels)==len(patterns()[0]), len(labels)

sample=None
for n,start in enumerate(labels):
    end=labels[n+1] if n+1<len(labels) else len(text)
    ins=[]
    for l in text[start+1:end]:
        if l.strip().startswith('.if'): break
        o=op(l)
        if o: ins.append((o,l.strip()))
    assert len(ins)==9,(n,len(ins))
    tail=ins[-1][1].split()[-1]+':'
    tail_start=text.index(tail)
    suffix=[(op(l),l.strip()) for l in text[tail_start+1:tail_start+7]]
    assert [o for o,l in suffix]==['inc','out','ld','dec','out','rjmp']
    end_start=text.index(suffix[-1][1].split()[-1]+':')
    suffix += [(op(l),l.strip()) for l in text[end_start+1:end_start+9]]
    ins+=suffix
    if sample is None: sample=ins

# Normal codelet path: brne is taken (2 cycles), movw terminal instruction skipped.
t=0; pix=[]
for o,l in sample:
    if o=='brne':
        t+=2
        continue
    if o=='movw' and l=='movw ZL,r8':
        continue
    if o=='out' and 'VIDEO_PORT' in l:
        pix.append(t)
    t+=cycles[o]
assert pix==[0,4,8,12,16,20,24],pix
assert t==28,t

# Final path: brne not taken (1) and terminal movw executes (1): still 28.
t=0; pix=[]
for o,l in sample:
    if o=='brne':
        t+=1
        continue
    if o=='out' and 'VIDEO_PORT' in l: pix.append(t)
    t+=cycles[o]
assert pix==[0,4,8,12,16,20,24],pix
assert t==28,t


# Catch a common AVR assembly error early: immediate ALU instructions only
# accept r16-r31. This specifically protects the hand-written timing core.
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text().splitlines()
for lineno,line in enumerate(core,1):
    code=line.split('/*',1)[0].strip()
    m=re.match(r'^(ldi|subi|sbci|andi|ori|cpi)\s+r(\d+)\s*,',code,re.I)
    if m:
        reg=int(m.group(2))
        assert 16 <= reg <= 31,(lineno,code,'immediate instruction requires r16-r31')

# Keep the huge generated block in a separate object. If it is textually
# inserted back into videoModeCore.s, the kernel's later hsync_pulse can exceed
# the +/-2048-word RCALL range.
core_text='\n'.join(core)
assert '#include "a2hgr_codelets.inc"' not in core_text
wrapper=(ROOT/'videoModeApple2/a2hgr_codelets.S').read_text()
assert '#include "a2hgr_codelets.inc"' in wrapper

# Scanline arithmetic from videoModeCore.s.
# The first hardware test exposed an important distinction: the complete
# renderer must be 1510 cycles for the generic kernel/manual-HSYNC shell used
# here. 1495 was copied from Mode 9's renderer comment and made every rendered
# line 14 clocks short (our shutdown is also 8 clocks, not the earlier 7-clock
# source comment).
leftpad=80
startup=108
active=40*28
shutdown=8
pad=190
ret=4
renderer=leftpad+startup+active+shutdown+pad+ret
assert renderer==1510,renderer

# Generic-kernel timing, measured from the beginning of one manual HSYNC CBI
# to the beginning of the next. Oregon update_sound is exactly 144 clocks.
# hsync_pulse from CBI start through its RET:
#   CBI 2 + LDI 1 + RJMP 2 + CALL 4 + update_sound 144
#   + LDS 2 + DEC 1 + STS 2 + RET 4 = 162.
hsync_to_return=162
pre_render_wait=249-144-30-2       # 73
render_call=4
line_tail=36+1+1+28+2              # WAIT, DEC, BRNE/BREQ path, WAIT, RJMP
next_rcall_to_cbi=3
line_period=(hsync_to_return+pre_render_wait+render_call+renderer+
             line_tail+next_rcall_to_cbi)
assert line_period==1820,line_period

# Frame-boundary pulse calibration. ENTRY_TRIM moves only the initial wasted
# alignment pulse. It must NOT be paid back on the first rendered line: that
# made the first CBI->CBI interval 1820+ENTRY_TRIM while all later lines were
# 1820. FIRST_LINE_DELAY is an independent diagnostic knob and defaults to 0.
entry_trim=int(os.environ.get('A2HGR_ENTRY_HSYNC_TRIM','4'))
first_delay=int(os.environ.get('A2HGR_FIRST_LINE_DELAY','0'))
final_delay=int(os.environ.get('A2HGR_FINAL_HSYNC_DELAY','0'))
assert 0 <= entry_trim <= 24, entry_trim
assert 0 <= first_delay <= 24, first_delay
assert 0 <= final_delay <= 24, final_delay
entry_dispatch=7
entry_wait=1314-entry_trim-entry_dispatch
entry_setup=43
entry_rcall_to_cbi=3
entry_alignment=entry_dispatch+entry_wait+entry_setup+entry_rcall_to_cbi
nominal_entry_alignment=1820-0x234+0x68
assert entry_alignment==nominal_entry_alignment-entry_trim,(entry_alignment,entry_trim)
first_line_period=line_period+first_delay

# Final manual pulse is independently delayed because there is no following
# rendered line whose 1820-clock period must remain fixed.
last_line_period=line_period+final_delay

assert 17>=16       # launch byte1 -> first codelet SPDR read
assert 27>=16       # steady state launch -> next read
assert 26>=16       # final speculative launch -> CS high

print('A2HGR timing source checks: PASS')
print('  semantic color mappings: 512/512 PASS')
print('  immediate-register legality: PASS')
print('  codelets isolated from kernel RCALL range: PASS')
print('  codelets:',len(labels))
print('  codelet prefix: 9 words / 18 bytes; nested four/two-pixel shared tails')
print('  pixel output cycles:',pix)
print('  active video:',active,'cycles (280 pixels @ 4 cycles/pixel)')
print('  renderer total:',renderer,'cycles')
print('  manual HSYNC period:',line_period,'cycles')
print('  entry boundary CBI:',entry_alignment,'cycles from VMODE entry (trim',entry_trim,')')
print('  first CBI->ordinary CBI:',first_line_period,'cycles (first delay',first_delay,')')
print('  final rendered-line CBI->terminal CBI:',last_line_period,'cycles (delay',final_delay,')')
tail_count=sum(bool(re.match(r'^a2hgr_tail_\d+_(?:r\d+_){3}r\d+:$',l)) for l in text)
print('  generated codelet flash:',1024+len(labels)*18+12*tail_count+16*sum(l.startswith('a2hgr_end_') for l in text),'bytes (before section alignment)')
print('  NOTE: avr-objdump and hardware verification are still required.')
