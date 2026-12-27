#!/usr/bin/env python3
"""Execute the hand walkability routine against independent probe sequences."""
from pathlib import Path
import tempfile,json,random
from avr_cycle_sim import Cpu,Program
ROOT=Path(__file__).resolve().parents[1]
code=(ROOT/'arcade/asm/optimized/enemy_walkable.s').read_text()+'''
HorizontalPassage:
    ldi r18,2
    rjmp TestProbe
VerticalPassage:
    ldi r18,1
TestProbe:
    lds r30,test_count
    ldi r31,0
    subi r30,lo8(-(test_modes))
    sbci r31,hi8(-(test_modes))
    st Z,r18
    lds r30,test_count
    ldi r31,0
    lsl r30
    subi r30,lo8(-(test_addresses))
    sbci r31,hi8(-(test_addresses))
    st Z+,r24
    st Z,r25
    lds r24,test_count
    inc r24
    sts test_count,r24
    lds r25,test_fail
    cp r24,r25
    breq TestBlocked
    ldi r24,1
    ret
TestBlocked:
    clr r24
    ret
'''
symbols=dict(arcade_game_state=0x200,test_count=0x300,test_fail=0x301,test_addresses=0x310,test_modes=0x320)
rng=random.Random(126);cases=0
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'walk.s';p.write_text(code);program=Program(p,symbols)
 coords=[(x,y) for x in (0,1,16,17,18,24,25,128,249,255) for y in range(256)]+[(rng.randrange(256),rng.randrange(256)) for _ in range(1000)]
 for x,y in coords:
  for direction in range(8):
   for fail in (0,1,2,3,4):
    cpu=Cpu(program);cpu.r[24]=x;cpu.r[22]=y;cpu.r[20]=direction+248
    cpu.sram[0x301]=fail
    escape=(x+y+fail)&1;cpu.sram[0x223]=escape
    cpu.r[28]=71;cpu.r[29]=93;cpu.run('ArcadeEnemyWalkable')
    a=(0x83a0-(((x-17)&255)>>3)*32+(y>>3))&65535
    offsets={0:(0,-32,-1,-33),2:(-32,-31,-64,-63),4:(1,-31,2,-30)}.get(direction,(0,1,32,33))
    count=0 if direction==4 and escape else fail or 4
    want=[(a+n)&65535 for n in offsets[:count]]
    actual=[cpu.sram[0x310+2*n]+256*cpu.sram[0x311+2*n] for n in range(cpu.sram[0x300])]
    assert list(cpu.sram[0x320:0x320+count])==[1 if direction in (0,4) else 2]*count
    assert actual==want,(x,y,direction,fail,actual,want)
    assert cpu.r[24]==int(count==4 and fail==0) and cpu.r[1]==0
    assert (cpu.r[28],cpu.r[29])==(71,93)
    cases+=1
 d=dict(passed=True,cases=cases,probe_order=True,short_circuit=True,ABI=True)
 (ROOT/'arcade/asm/walkable-source-tests.json').write_text(json.dumps(d,indent=2)+'\n');print(d)
