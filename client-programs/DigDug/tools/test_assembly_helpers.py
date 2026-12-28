#!/usr/bin/env python3
"""Execute maintained AVR helper source against independent native field rules."""
from pathlib import Path
import json,sys,tempfile
from avr_cycle_sim import Cpu,Program
ROOT=Path(__file__).resolve().parents[1]
symbols=dict(arcade_rocks=0x200,arcade_enemies=0x300,spawn_raw=0x400,spawn_called=0x401,spawn_slot=0x402)
code=(ROOT/'arcade/asm/optimized/rock_access.s').read_text()+'\n'+(ROOT/'arcade/asm/optimized/enemy_fire.s').read_text()+'''
ArcadeSpawn:
    sts spawn_called,r24
    sts spawn_slot,r22
    lds r24,spawn_raw
    ret
'''
with tempfile.TemporaryDirectory() as temp:
 path=Path(temp)/'helpers.s';path.write_text(code);program=Program(path,symbols)
 def execute(name,slot,record=None,enemy=None,raw=0):
  cpu=Cpu(program);cpu.r[24]=slot
  for reg in [*range(2,18),28,29]:cpu.r[reg]=(reg*7+13)&255
  if record is not None and 1<=slot<=6:cpu.sram[0x200+(slot-1)*3:0x200+slot*3]=record
  if enemy is not None:cpu.sram[0x300+slot*11:0x300+(slot+1)*11]=enemy
  cpu.sram[0x400]=raw
  saved={reg:cpu.r[reg] for reg in [*range(2,18),28,29]}
  before=bytes(cpu.sram[0x200:0x400])
  cycles=cpu.run(name)
  assert cpu.r[1]==0 and all(cpu.r[r]==v for r,v in saved.items()),('ABI',name,slot)
  assert bytes(cpu.sram[0x200:0x400])==before,('Unexpected actor write',name,slot)
  return cpu.r[24],cpu,cycles
 cases=0
 for slot in range(256):
  valid=1<=slot<=6
  for value in (range(256) if valid else (0,255)):
   record=bytes([value,value,value])
   expected={'ArcadeRockY':value&248 if valid else 96,
             'ArcadeRockFlags':(255 if value==255 else value&223) if valid else 255,
             'ArcadeRockHit':255 if valid and value!=255 and value&32 else 0,
             'ArcadeRockTimer':value if valid else 0,
             'ArcadeRockSprite':(30+(value&7) if (value&7)<2 else 114+(value&7) if (value&7)<4 else 50) if valid else 30}
   for name,result in expected.items():
    got,cpu,cycles=execute(name,slot,record=record);assert got==result,(name,slot,value,got,result);cases+=1
 for slot in (0,1,3,6,7,255):
  flags_values=range(256) if slot in (1,6) else (0,16,32,128,255)
  for flags in flags_values:
   for y in (0,7,8,248):
    for timer in (0,3,4,255):
     for raw in (0,1,17,255):
      show=1<=slot<=6 and not flags&16 and not (not y&248 and flags&128 and timer<4)
      result=((raw<<4)+1)&255 if show and raw else 0
      got,cpu,cycles=execute('ArcadeRockX',slot,record=bytes([y,flags,timer]),raw=raw)
      assert got==result,('RockX',slot,flags,y,timer,raw,got,result)
      assert bool(cpu.sram[0x401])==show and (not show or cpu.sram[0x401:0x403]==bytes([1,slot])),('Spawn arguments',slot)
      cases+=1
 fire_cases=0
 for slot in (0,7):
  for state in (0,1,2,4,255):
   for control in range(256):
    for flags in (0,64,255):
     for timer in (0,1,2,3,4,5,255):
      r=control&3
      expected=0
      if state==1 and not control&128 and flags&64:
       expected=1 if timer==4 else (1 if r>=2 else 2) if timer==3 else (3 if r==0 else 2 if r==1 else 0) if timer==2 else 3 if timer==1 and r==0 else 0
      record=bytes([state,flags,control,0,0,0,0,timer,0,0,0])
      got,cpu,cycles=execute('ArcadeEnemyFireLength',slot,enemy=record)
      assert got==expected,('Fire',slot,state,control,flags,timer,got,expected);fire_cases+=1
 print('Assembly helper source: PASS',cases,'rock cases;',fire_cases,'fire cases; exact values, ABI and read-only state')
 (ROOT/'arcade/asm/helper-source-tests.json').write_text(json.dumps(dict(passed=True,rock_cases=cases,fire_cases=fire_cases,ABI=True),indent=2)+'\n')
