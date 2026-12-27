#!/usr/bin/env python3
"""Exhaust the optimized movement entry and its saved-register contract."""
from pathlib import Path
import tempfile,json
from avr_cycle_sim import Cpu,Program
R=Path(__file__).resolve().parents[1]
full=(R/'arcade/asm/optimized/enemy_step.s').read_text()
source=full.split('.L207:\n')[0]
source+='''.L207:
    sts active,r24
    sts active+1,r18
    sts active+2,r28
    sts active+3,r29
    sts active+4,r25
'''+''.join('    pop r%d\n'%r for r in reversed((*range(10,18),28,29)))+'''    ret
ArcadeEnemyDeflate:
    sts deflate,r24
    ret
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'entry.s';p.write_text(source);program=Program(p,dict(arcade_enemies=0x800,active=0x500,deflate=0x510));cases=0
 for n in range(256):
  for state in range(256):
   c=Cpu(program);address=0x800+n*11;c.sram[address]=state;c.sram[0x500:0x505]=bytes([255]*5);c.sram[0x510]=255;c.r[24]=n
   saved={r:(r*9+31)&255 for r in [*range(2,18),28,29]}
   for r,v in saved.items():c.r[r]=v
   c.run('ArcadeEnemyStep')
   if state&188:
    assert c.sram[0x510]==n and list(c.sram[0x500:0x505])==[255]*5
   else:
    assert list(c.sram[0x500:0x505])==[n,0,address&255,address>>8,state] and c.sram[0x510]==255
   assert c.r[1]==0 and all(c.r[r]==v for r,v in saved.items())
   assert c.sram[address]==state
   cases+=1
 d=dict(passed=True,cases=cases,all_byte_slots_and_states=True,ABI=True,actor_pointer=True,read_only_actor=True,frame_registers=10)
 (R/'arcade/asm/step-entry-source-tests.json').write_text(json.dumps(d,indent=2)+'\n');print(d)
