#!/usr/bin/env python3
"""Exhaust the linked leaf age dispatcher and audit main's persistent frame."""
import hashlib,json,re
from pathlib import Path
from avr_model import AVR

root=Path(__file__).resolve().parents[1];out=root/'default/age-dispatch-validation'
sym={v[-1]:int(v[0],16)&65535 for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
age_address=sym['previewAge']
notice_address=sym['skillNoticeFields']
class AgeMemory(bytearray):
    def __setitem__(self,key,value):
        assert key in (age_address,notice_address),('unexpected memory write',key)
        self.writes+=1
        super().__setitem__(key,value)

cpu=AVR(None);cpu.mem=AgeMemory(65536);cpu.mem.writes=0
pattern=[(i*29+7)&255 for i in range(32)];pattern[1]=0
saved=[1,*range(2,18),28,29];cycles=set();cases=0
def check(age,fields,notice=None):
    global cases
    cpu.r=pattern.copy();cpu.setword(24,fields)
    if notice is None:notice=(fields*37+13)&255
    bytearray.__setitem__(cpu.mem,age_address,age)
    bytearray.__setitem__(cpu.mem,notice_address,notice);cpu.mem.writes=0
    cpu.calls=[0];cpu.stack=[];cpu.cycles=0
    cpu.c=fields&1;cpu.z=(fields>>1)&1;cpu.s=(fields>>2)&1;cpu.t=age&1
    cpu.run(sym['Game_DisplayFieldsElapsed'],0)
    assert cpu.mem[age_address]==min(8,age+fields),(age,fields,cpu.mem[age_address])
    assert cpu.mem[notice_address]==max(0,notice-fields)
    assert cpu.mem.writes==2 and not cpu.stack and not cpu.calls
    assert all(cpu.r[r]==pattern[r] for r in saved),'callee-saved/zero register'
    cycles.add(cpu.cycles);cases+=1

for age in range(9):
    for fields in range(65536):check(age,fields)
for age in range(9,256):
    for fields in (0,1,2,7,8,255,256,32767,65535):check(age,fields)
for notice in range(256):
    for fields in (0,1,2,7,8,119,120,121,255,256,65535):check(0,fields,notice)

def function_body(path,name):
    text=path.read_text();headers=list(re.finditer(r'^([0-9a-f]+) <([^>]+)>:',text,re.M))
    i=next(i for i,h in enumerate(headers) if h[2]==name)
    return text[headers[i].end():headers[i+1].start()]
before=function_body(out/'MEGALEMM.lss','main');after=function_body(root/'default/MEGALEMM.lss','main')
leaf=function_body(root/'default/MEGALEMM.lss','Game_DisplayFieldsElapsed')
assert not re.search(r'\b(push|pop|call|rcall)\b',leaf),'dispatcher is not stack-free leaf code'
assert '__prologue_saves__+0x14' in before
assert re.search(r'ldi\s+r26, 0x00',before) and re.search(r'ldi\s+r27, 0x00',before)
assert '__prologue_saves__' not in after and not re.search(r'\b(push|pop)\b',after)
# Shared prologue has 18 saved registers, two bytes per entry; skip 0x14/2.
old_frame=18-0x14//2
assert old_frame==8
report=dict(passed=True,cases=cases,elapsed_fields_tested='all uint16 values for every valid age 0..8',
    main_persistent_stack_before=old_frame,main_persistent_stack_after=0,
    age_dispatcher_own_stack_bytes=0,cycles_excluding_entry_call=[min(cycles),max(cycles)],
    writes_only_preview_age_and_skill_notice=True,notice_saturates_at_zero=True,abi_preserved=True,
    rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
(out/'age.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
