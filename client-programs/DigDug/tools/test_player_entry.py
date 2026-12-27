#!/usr/bin/env python3
"""Execute actual player-selector/entry assembly, including coordinate carries and terrain lifetime."""
from pathlib import Path
from avr_cycle_sim import Cpu,Program
root=Path(__file__).resolve().parents[1];program=Program(root/'kernel_local/player_entry.s',{'arcade_game_state':0x300,'arcade_demo':0x400,'arcade_intro':0x500,'vram':0x600})
program.labels['Actor']=len(program.instructions);cpu=Cpu(program);saved_regs=[*range(2,18),28,29]
for r in saved_regs:cpu.r[r]=(r*37+19)&255
saved=[cpu.r[r] for r in saved_regs];count=0
def run(label):
 cpu.pc=program.labels[label];cpu.call_stack=[]
 while cpu.pc<len(program.instructions):
  if not cpu.step():break
 return cpu.pc==len(program.instructions)
def check(g):
 global count
 cpu.sram[0x300:0x336]=bytes(g);before=bytes(cpu.sram);hit=run('ArcadeDrawPlayer')
 flags=g[5];anim=g[6];base={0:0,4:26,6:52}.get(g[2]&15,65)
 if flags&128:pose=7 if anim==28 else 8 if anim>=76 else 9+((anim-20)&3)
 else:pose=7 if g[24]&1 else 6 if flags&8 else (5 if g[23]&4 else 4) if g[23]&2 else ((anim>>1)&1)+(0 if flags&16 else 2)
 assert hit==not_hidden(g)
 if hit:
  assert cpu.r[20]==base+pose
  assert cpu.r[24]+256*cpu.r[25]==(g[0]-17)&65535
  assert cpu.r[22]+256*cpu.r[23]==g[1]+16
 assert bytes(cpu.sram)==before and cpu.r[1]==0 and [cpu.r[r] for r in saved_regs]==saved
 count+=1
def not_hidden(g):return not(g[5]&128 and g[6]==50)
for flags in range(256):
 for anim in range(256):
  g=[0]*54;g[0]=(flags*31+anim)&255;g[1]=(anim*37+flags)&255;g[2]=(flags+anim)&15;g[5]=flags;g[6]=anim;g[23]=(flags>>2)&7;g[24]=(anim>>2)&3;check(g)
for x in (0,16,17,225,255):
 for y in (0,239,240,255):
  for direction in range(16):
   g=[0]*54;g[0]=x;g[1]=y;g[2]=direction;g[5]=16;check(g)
# Preserve all non-shaft bytes. Native center-shaft endpoints and wall codes
# come from CPU0 $190A; these exact tiles must exist before gameplay resumes.
original=bytearray((n*37+19)&255 for n in range(1008))
for row in range(4,19):original[row*28+12:row*28+14]=bytes([143,143] if row==4 else [140,140] if row==18 else [131,130] if row<12 else [151,150])
cpu.sram[0x600:0x9f0]=original;cpu.sram[0x500]=1;cpu.sram[0x307]=1;cpu.sram[0x400:0x403]=bytes((193,8,1));frames=0
while cpu.sram[0x401]<128:
 before=bytes(cpu.sram);run('ArcadeEntryTerrain');frames+=1;assert frames<382
 x,y,phase=cpu.sram[0x400:0x403];assert 113<=x<=193 and 8<=y<=128 and (x==113 or y==8)
 expected=original.copy()
 for row in range(4,19):
  if x!=113 or y+31<row*8:expected[row*28+12:row*28+14]=bytes([205 if row==4 else 142 if row<12 else 162])*2
 assert cpu.sram[0x600:0x9f0]==expected
 assert cpu.sram[:0x400]==before[:0x400] and cpu.sram[0x403:0x600]==before[0x403:0x600] and cpu.sram[0x9f0:]==before[0x9f0:]
 assert [cpu.r[r] for r in saved_regs]==saved and cpu.r[1]==0
 assert run('ArcadeDrawPlayer')
 if y<128:
  assert cpu.r[24]+256*cpu.r[25]==x-17 and cpu.r[22]+256*cpu.r[23]==y+16
  assert cpu.r[20]==(28+((y>>2)&1) if x==113 else 52+((x>>2)&1))
assert cpu.sram[0x600:0x9f0]==original and cpu.sram[0x402]==0
# An explicit skip also clears the presentation before ordinary native logic.
for x,y in ((193,8),(113,8),(113,80)):
 cpu.sram[0x400:0x403]=bytes((x,y,1));cpu.sram[0x500]=1;run('ArcadeEntryTerrain');cpu.sram[0x500]=0;run('ArcadeEntryTerrain')
 assert cpu.sram[0x600:0x9f0]==original and cpu.sram[0x400:0x403]==bytes((113,128,0))
# Other rounds and frontend modes retain their own script scratch/map.
for mode,round in ((0,2),(1,2),(1,255),(4,1),(16,1),(32,1),(64,1),(128,1)):
 cpu.sram[0x500]=mode;cpu.sram[0x307]=round;cpu.sram[0x400:0x403]=bytes((193,8,1))
 before=bytes(cpu.sram);run('ArcadeEntryTerrain');assert bytes(cpu.sram)==before
 assert [cpu.r[r] for r in saved_regs]==saved and cpu.r[1]==0
print('Player/entry assembly: PASS',count,'normal selector/coordinate cases;',frames,'entry fields; exact shaft restore/abort, map/state and ABI guards')
