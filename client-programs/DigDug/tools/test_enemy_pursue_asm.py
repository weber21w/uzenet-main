#!/usr/bin/env python3
"""Execute maintained pursuit ASM against independent byte-level selection rules."""
from pathlib import Path
import random,tempfile,json
from avr_cycle_sim import Cpu,Program
R=Path(__file__).resolve().parents[1];rng=random.Random(127)
code=(R/'arcade/asm/optimized/enemy_pursue.s').read_text()+'''
ArcadeEnemyWalkable:
    sts called,r20
    sts called+1,r24
    sts called+2,r22
    lds r24,walk_result
    ret
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'pursue.s';p.write_text(code);program=Program(p,dict(arcade_game_state=0x200,called=0x400,walk_result=0x410))
 cases=[]
 for pos in range(256):
  for target in (0,8,pos,(pos+1)&255,(pos-1)&255,255):
   for vertical in (0,255):
    for kind in (0,1):
     for escape in (0,1):cases.append((pos,target,vertical,kind,escape))
 cases += [(rng.randrange(256),rng.randrange(256),rng.randrange(256),rng.randrange(256),rng.randrange(256)) for _ in range(20000)]
 for pos,target,vertical,kind,escape in cases:
  c=Cpu(program);actor=[rng.randrange(256) for _ in range(11)];actor[0]=kind;actor[4 if vertical else 3]=pos
  c.sram[0x300:0x30b]=bytes(actor);c.sram[0x200+bool(vertical)]=target;c.sram[0x223]=escape;c.sram[0x400:0x403]=bytes([255]*3)
  walk=rng.randrange(2);c.sram[0x410]=walk;c.r[24]=0;c.r[25]=3;c.r[22]=vertical
  saved={r:(r*11+9)&255 for r in [*range(2,18),28,29]}
  for r,v in saved.items():c.r[r]=v
  wanted=actor[:];effective=(8 if vertical else 0) if not kind&1 and escape&1 else target
  direction=None if not kind&1 and effective==pos else ((4 if effective>=pos else 0) if vertical else (2 if effective>=pos else 6))
  if direction is not None:wanted[10]=direction
  invoke=direction is not None and ((actor[9]+4)&7)!=direction
  c.run('Pursue')
  assert list(c.sram[0x300:0x30b])==wanted,(actor,vertical,target,escape)
  assert c.r[24]==(walk if invoke else 0)
  assert list(c.sram[0x400:0x403])==([direction,actor[3],actor[4]] if invoke else [255]*3)
  assert c.r[1]==0 and all(c.r[r]==v for r,v in saved.items())
 d=dict(passed=True,cases=len(cases),candidate_side_effects=True,reverse_rejection=True,ABI=True)
 (R/'arcade/asm/pursue-source-tests.json').write_text(json.dumps(d,indent=2)+'\n');print(d)
