#!/usr/bin/env python3
"""Exhaust all uint16 terrain probes and byte bank phases in maintained AVR ASM."""
from pathlib import Path
import json,tempfile
from avr_cycle_sim import Cpu,Program
from validate_graphics_contract import array_values
ROOT=Path(__file__).resolve().parents[1]
symbols=dict(vram=0x200,arcade_tile_codes=0x2000,arcade_game_state=0x800,test_count=0x900,test_slots=0x910)
code=(ROOT/'arcade/asm/optimized/enemy_read.s').read_text()+'\n'+(ROOT/'arcade/asm/optimized/enemy_frame.s').read_text()+'''
ArcadeEnemyUpdate:
    lds r30,test_count
    clr r31
    subi r30,lo8(-(test_slots))
    sbci r31,hi8(-(test_slots))
    st Z,r24
    lds r24,test_count
    inc r24
    sts test_count,r24
    ldi r24,229
    ret
'''
codes=bytes(array_values(ROOT/'arcade/generated/game_assets.inc','arcade_tile_codes'))
def reference(address,vram):
 offset=address-0x8000
 if not 0<=offset<1024:return 0
 column,row=offset//32,offset&31
 if (column<2 or column>=30) and not 2<=row<=29:return 0
 if column>=30:return 12
 cell=(row+2)*28+29-column if column>=2 else (34+column)*28+29-row
 return codes[vram[cell]&127]
with tempfile.TemporaryDirectory() as temp:
 path=Path(temp)/'navigation.s';path.write_text(code);program=Program(path,symbols)
 for seed in (17,53,129):
  cpu=Cpu(program);vram=bytes(((n*37+seed)&255) for n in range(1024))
  cpu.sram[0x200:0x600]=vram;cpu.flash[0x2000:0x2000+len(codes)]=codes
  preserved=[*range(2,18),28,29]
  for r in preserved:cpu.r[r]=(r*7+19)&255
  saved=[cpu.r[r] for r in preserved]
  for address in range(65536):
   cpu.r[24]=address&255;cpu.r[25]=address>>8
   cpu.cycles=0;cpu.call_stack=[];cpu.run('Read')
   assert cpu.r[24]==reference(address,vram),(seed,address,cpu.r[24],reference(address,vram))
   assert cpu.r[1]==0 and [cpu.r[r] for r in preserved]==saved,('Read ABI',address)
  assert cpu.sram[0x200:0x600]==vram,'Terrain reader wrote map'
 for phase in range(256):
  cpu=Cpu(program);cpu.sram[0x800+27]=phase
  for r in [*range(2,18),28,29]:cpu.r[r]=(r*3+19)&255
  saved={r:cpu.r[r] for r in [*range(2,18),28,29]}
  cpu.run('ArcadeEnemiesFrame')
  start=(phase&1)*4
  assert cpu.sram[0x800+27]==(phase+1)&255
  assert cpu.sram[0x900]==4 and list(cpu.sram[0x910:0x914])==list(range(start,start+4)),phase
  assert cpu.r[1]==0 and all(cpu.r[r]==v for r,v in saved.items()),('Frame ABI',phase)
 result=dict(passed=True,terrain_addresses=3*65536,phase_cases=256,ABI=True,read_only_terrain=True)
 (ROOT/'arcade/asm/navigation-source-tests.json').write_text(json.dumps(result,indent=2)+'\n')
 print('Enemy navigation ASM: PASS',3*65536,'terrain probes;',256,'bank phases; exact values/order, ABI and read-only map')
