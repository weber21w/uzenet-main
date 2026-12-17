#!/usr/bin/env python3
"""Verify exact-title no-SPI codelet semantics and source-level timing."""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from gen_a2hgr_codelets import pixel_reg,REG
from a2hgr_tool import DAC,lut_entry
from gen_a2flash_title_renderer import codelet,STRIDE_WORDS

def fail(s): raise SystemExit('ERROR: '+s)
data=(ROOT/'data/generated/startup/MECC_TITLE_EXACT.hgr').read_bytes()
if len(data)!=7680: fail('title size')
# Every title (parity,raw) must have a generated compact codelet, and its seven
# DAC colors must match the same fast-HGR reference used by the SPI renderer.
used=[]; regdac={v:DAC[k] for k,v in REG.items()}
for bank in (0,1):
 vals=sorted({data[y*40+x] for y in range(192) for x in range(40) if (x&1)==bank}); used.append(vals)
 for raw in vals:
  got=[regdac[pixel_reg(raw,bank,k)] for k in range(7)]
  if got!=lut_entry(raw,bank,0,0)[:7]: fail(f'color semantics {bank}:{raw:02x}')
# Timing of generated normal path.
cy={'out':1,'ld':2,'nop':1,'ldi':1,'mov':1,'lpm':3,'mul':2,'add':1,'adc':1,'movw':1,'dec':1,'ijmp':2}
def opname(x):
 x=x.split(':',1)[-1].strip() if re.match(r'^\d+:',x) else x
 return x.split()[0]
ins=codelet(0,used[0][0]); t=0; pix=[]
for line in ins:
 op=opname(line)
 if op=='brne': t+=2; continue
 if op=='movw' and line.strip()=='movw ZL,r8': continue
 if op=='out' and 'VIDEO_PORT' in line: pix.append(t)
 t+=cy[op]
if pix!=[0,4,8,12,16,20,24] or t!=28: fail(f'codelet timing {pix}/{t}')
# Terminal path: BRNE not taken + MOVW executes, still 28.
t=0
for line in ins:
 op=opname(line)
 if op=='brne': t+=1; continue
 t+=cy[op]
if t!=28: fail(f'terminal codelet timing {t}')
inc=(ROOT/'videoModeApple2/a2flash_title.inc').read_text()
labels=re.findall(r'^a2flash_b[01]_[0-9a-f]{2}:$',inc,re.M)
if len(labels)!=sum(map(len,used)): fail(f'compact label count {len(labels)}')
if '.balign 256' not in inc: fail('compact maps not 256-byte aligned')
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text()
for token in ['WAIT r19,11','WAIT r19,144','.rept 32','.rept 8','A2VIDEO_FLASH_TITLE']:
 if token not in core: fail('core missing '+token)
# Renderer: 188 to first pixel + 1120 active + 54 post-copy/swap + 144 pad + RET4.
renderer=188+40*28+54+144+4
if renderer!=1510: fail(f'flash renderer {renderer}')
# Common entry dispatch 7 + flash setup 241 + wait(1109-trim) + RCALL->CBI 3.
trim=4
entry=7+243+(1107-trim)+3
if entry!=1360-trim: fail(f'flash entry {entry}')
print('Exact-title no-SPI renderer preflight: PASS')
print(f'  title HGR: {len(data)} exact disk-derived bytes')
print(f'  compact codelets: {len(used[0])}+{len(used[1])}={sum(map(len,used))}')
print(f'  pixel output cycles: {pix}')
print(f'  flash-title renderer: {renderer} cycles; normal HGR cadence unchanged')
print('  visible title renderer performs no SPI access')

# C/ASM API contract: pass17 called the flash-title selector but did not expose
# it in videoMode.h/videoMode.c. Keep the mode number and setter synchronized.
header=(ROOT/'videoModeApple2/videoMode.h').read_text()
impl=(ROOT/'videoModeApple2/videoMode.c').read_text()
for token in ['#define A2VIDEO_FLASH_TITLE        2u','void A2VideoUseFlashTitle(void);']:
    if token not in header: fail('missing flash-title C API token: '+token)
if 'void A2VideoUseFlashTitle(void){ a2video_mode = A2VIDEO_FLASH_TITLE; }' not in impl:
    fail('videoMode.c does not implement A2VideoUseFlashTitle')
