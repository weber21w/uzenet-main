#!/usr/bin/env python3
"""Check actual optimized update instructions with independent helper contracts."""
from pathlib import Path
import tempfile,random,json
from avr_cycle_sim import Cpu,Program
R=Path(__file__).resolve().parents[1];rng=random.Random(128)
code=(R/'arcade/asm/optimized/enemy_update.s').read_text().replace('__zero_reg__','r1')+'''
ArcadeEnemyInflationSprite:
    sts inflate_call,r24
    ldi r24,77
    std Y+8,r24
    ret
ArcadeHarpoonReset:
    ldi r24,1
    sts reset_call,r24
    clr r24
    sts arcade_game_state+18,r24
    ret
ArcadeEnemyStep:
    sts step_call,r24
    ret
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'update.s';p.write_text(code);program=Program(p,dict(arcade_game_state=0x200,arcade_enemies=0x300,inflate_call=0x400,reset_call=0x401,step_call=0x402))
 cases=[(state,n,paused,hook,anim) for state in range(256) for n in range(8) for paused in (0,128) for hook in (0,n+1) for anim in (3,7,255)]
 for state,n,paused,hook,anim in cases:
  c=Cpu(program);actors=[rng.randrange(256) for _ in range(88)];g=[rng.randrange(256) for _ in range(54)];at=n*11;actors[at]=state;g[5]=paused;g[18]=(hook<<4)|3;g[45+n]=anim
  want=actors[:];wg=g[:];infl=255;reset=255;step=255
  if not state&254 and not paused:
   direction=actors[at+9]&7
   if direction==2:want[at+2]&=251
   elif direction==6:want[at+2]|=4
  if state&128:want[at+8]=38 if state&1 else 34
  if state&124:infl=n;want[at+8]=77
  if state&128 and hook==n+1:reset=1;wg[18]=0;wg[23]&=253
  if not state&252:
   if state&2:
    wg[45+n]=(anim+1)&255;want[at+8]=(42 if state&1 else 40)+((wg[45+n]&15)<8)
   elif not paused and (not state&1 or not actors[at+1]&64):
    wg[45+n]=(anim+1)&255;want[at+8]=(36+((wg[45+n]&7)>=4)) if state&1 else (32+((wg[45+n]&15)>=4))
  if not paused:step=n
  c.sram[0x200:0x236]=bytes(g);c.sram[0x300:0x358]=bytes(actors);c.sram[0x400:0x403]=bytes([255]*3);c.r[24]=n
  saved={r:(r*7+11)&255 for r in [*range(2,18),28,29]}
  for r,v in saved.items():c.r[r]=v
  c.run('ArcadeEnemyUpdate')
  assert list(c.sram[0x200:0x236])==wg,(state,n,paused,hook,anim,'globals')
  assert list(c.sram[0x300:0x358])==want,(state,n,paused,hook,anim,'actors')
  assert list(c.sram[0x400:0x403])==[infl,reset,step]
  assert c.r[1]==0 and all(c.r[r]==v for r,v in saved.items())
 d=dict(passed=True,cases=len(cases),all_state_bytes=True,helper_contracts=True,ABI=True)
 (R/'arcade/asm/update-source-tests.json').write_text(json.dumps(d,indent=2)+'\n');print(d)
