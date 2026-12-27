#!/usr/bin/env python3
"""Run the actual fire-clearance block and Walk turn-counter indexing."""
from pathlib import Path
import tempfile,json,re
from avr_cycle_sim import Cpu,Program
R=Path(__file__).resolve().parents[1];s=(R/'arcade/asm/optimized/enemy_step.s').read_text()
block=s[s.index('.LBB85:'):s.index('.LBB87:')].replace('__zero_reg__','r1')
block+='''    ret
Read:
    lds r30,test_count
    clr r31
    lsl r30
    subi r30,lo8(-(test_trace))
    sbci r31,hi8(-(test_trace))
    st Z+,r24
    st Z,r25
    lds r24,test_count
    inc r24
    sts test_count,r24
    lds r25,test_fail
    cp r24,r25
    ldi r24,1
    brne TestAccepted
    clr r24
TestAccepted:
    ldi r18,91
    ldi r19,141
    ldi r20,198
    ldi r21,199
    ldi r22,200
    ldi r23,201
    ldi r25,254
    ldi r26,202
    ldi r27,203
    ret
Open:
    ret
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'fire.s'
 # Check the interpreter features exercised by the actual fragment, including
 # negative immediates encoded as bytes and both CPSE instruction widths.
 interpreter_cases=0
 for immediate in (-128,-1,0,1,96,128,255):
  p.write_text(f'Test:\nsubi r24,{immediate}\nsbci r25,124\nret\n');ip=Program(p,{})
  for low in range(256):
   c=Cpu(ip);c.r[24]=low;c.r[25]=128;c.run('Test')
   assert c.get_word(24)==((0x8000+low)-(0x7c00+(immediate&255)))&65535
   interpreter_cases+=1
 for instruction,cycles in (('ldi r24,99',6),('lds r24,512',7)):
  p.write_text('Test:\ncpse r18,r19\n'+instruction+'\nret\n');ip=Program(p,{})
  for equal in (False,True):
   c=Cpu(ip);c.r[18]=1;c.r[19]=1 if equal else 2;c.sram[512]=99;c.zero=True;c.carry=True;c.run('Test')
   assert c.r[24]==(0 if equal else 99) and c.cycles==cycles and c.zero and c.carry
   interpreter_cases+=1
 p.write_text(block);program=Program(p,dict(test_count=0x200,test_trace=0x210,test_fail=0x230));cases=0
 for x in range(1,256,8):
  for y in range(0,256,8):
   for direction in (2,6):
    for fail in range(7):
     c=Cpu(program);c.r[14]=x;c.r[15]=y;c.r[19]=direction;c.r[25]=2;c.r[13]=5;c.r[8]=87;c.r[9]=121;c.sram[0x230]=fail
     c.run('.LBB85')
     a=(0x83a0-(((x-17)&255)>>3)*32+(y>>3)-(32 if direction==6 else 0))&65535
     step=-64 if direction==2 else 64;expected=[];remaining=3
     while remaining:
      a=(a+step)&65535
      expected.append(a)
      if len(expected)==fail:break
      expected.append((a+1)&65535)
      if len(expected)==fail:break
      remaining-=1
     actual=[c.sram[0x210+2*n]+256*c.sram[0x211+2*n] for n in range(c.sram[0x200])]
     assert actual==expected and c.r[12]==remaining,(x,y,direction,fail,actual,expected)
     assert c.r[13]==5 and c.r[8]==87 and c.r[9]==121 and c.r[1]==0
     cases+=1
 # Extract the actual three pointer constructions used after Walk's AI calls.
 tail=s[s.index('.L261:'):];snippets=re.findall(r'\tldi r30,lo8\((arcade_game_state(?:\+37)?)\)\n\tldi r31,hi8\(\1\)\n\tadd r30,r13\n\tadc r31,r1',tail)
 assert len(snippets)==3
 pointer_cases=0
 for base in snippets:
  text=f'ldi r30,lo8({base})\nldi r31,hi8({base})\nadd r30,r13\nadc r31,r1\nret\n'
  p.write_text('TestPointer:\n'+text);program=Program(p,dict(arcade_game_state=0x2e9))
  for slot in range(256):
   c=Cpu(program);c.r[13]=slot;c.run('TestPointer');assert c.get_word(30)==0x2e9+(37 if base.endswith('+37') else 0)+slot;pointer_cases+=1
 d=dict(passed=True,interpreter_cases=interpreter_cases,fire_cases=cases,turn_pointer_cases=pointer_cases,read_order=True,short_circuit=True,call_clobbers=True,slot_and_r8_r9_preserved=True)
 (R/'arcade/asm/fire-register-source-tests.json').write_text(json.dumps(d,indent=2)+'\n');print(d)
