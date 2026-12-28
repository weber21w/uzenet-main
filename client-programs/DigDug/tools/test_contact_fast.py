#!/usr/bin/env python3
"""Execute actual contact assembly over complete byte-coordinate pairs and hit edges."""
from pathlib import Path
from avr_cycle_sim import Cpu,Program
r=Path(__file__).resolve().parents[1];p=Program(r/'kernel_local/contact_fast.s',{'arcade_game_state':0x300,'arcade_enemies':0x400,'arcade_life':0x500})
p.labels['ArcadePlayerHit']=len(p.instructions);cpu=Cpu(p);protected=[*range(2,18),28,29]
for n in protected:cpu.r[n]=(n*37+19)&255
saved=[cpu.r[n] for n in protected]
cpu.sram[0x400:0x458]=bytes([188]+[0]*10)*8
count=0
def check(px,py,ex,ey,fire=False,slot=0,state=0,cause=0):
 global count
 cpu.sram[0x300:0x302]=bytes((px,py));cpu.sram[0x503]=cause
 at=0x400+11*slot;cpu.sram[at]=state;cpu.sram[at+3:at+5]=bytes((ex,ey))
 cpu.r[24]=ex;cpu.r[22]=ey;cpu.pc=p.labels['ArcadePlayerFireHit' if fire else 'ArcadePlayerContact'];cpu.call_stack=[]
 while cpu.pc<len(p.instructions):
  if not cpu.step():break
 hit=cpu.pc==len(p.instructions)
 want=not cause&128 and ((abs(px-ex)<11 and abs(py-ey)<11) if fire else (not state&188 and abs(px-ex)+abs(py-ey)<10))
 assert hit==want,(px,py,ex,ey,fire,state,cause)
 if hit:assert cpu.r[24]==int(fire) and cpu.r[22]==(0 if fire else slot)
 cpu.sram[at]=188;count+=1
for a in range(256):
 for b in range(256):
  check(a,128,b,128);check(128,a,128,b)
  check(a,128,b,128,True);check(128,a,128,b,True)
for px,py in ((0,0),(255,255),(128,128),(0,255)):
 for dx in range(-11,12):
  for dy in range(-11,12):
   check(px,py,(px+dx)&255,(py+dy)&255)
   check(px,py,(px+dx)&255,(py+dy)&255,True)
for state in range(256):
 for slot in range(8):
  check(128,128,128,128,slot=slot,state=state)
for cause in range(256):
 check(128,128,128,128,cause=cause);check(128,128,128,128,True,cause=cause)
assert [cpu.r[n] for n in protected]==saved and cpu.r[1]==0
print('Contact assembly: PASS',count,'geometry/mask/slot/guard cases, full byte-coordinate pairs, ABI registers; damage handler checked separately')
