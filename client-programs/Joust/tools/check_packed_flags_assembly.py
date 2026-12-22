"""Actual AVR packed fields: all raw neighbors, legal values and object slots."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
# Avoid production ram.c's allocation; the fixture owns its guarded RAM image.
source=(ROOT/'src/ram.c').read_text();start=source.index('#if JOUST_PACKED_BIRD_FLAGS');end=source.index('\n#endif',start)+len('\n#endif')
ref=b/'packed_flags_reference.c';ref.write_text('#include "joust7800_ram.h"\n'+source[start:end])
asm=b/'packed_flags_check.S';s='#include "joust_asm_offsets.h"\n#include "native_packed_flags_avr.inc"\n'
for write in (False,True):
 name='PackedWrite' if write else 'PackedRead';s+=f'.section .text.{name},"ax",@progbits\n.global {name}\n{name}:\n'
 s+='ldi r30,lo8(ram+JO_ObjectPackedFlags)\nldi r31,hi8(ram+JO_ObjectPackedFlags)\nadd r30,r24\nadc r31,r1\n'
 for field in range(5):
  s+=f'cpi r22,{field}\nbrne 1f\n'
  s+=(f'JP_STORE r20,{0x4000+field}\n' if write else f'JP_LOAD r24,{0x4000+field}\n')+'ret\n1:\n'
 s+='ret\n'
asm.write_text(s)
elf=b/'packed_flags_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections',*['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',b/'kernel')],str(ROOT/'tests/native_packed_flags_avr.c'),str(ref),str(asm),str(ROOT/'tools/native_packed_code_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['packed_result']),'critical',str(dump),str(sym['packed_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['packed_error']&4095],case=int.from_bytes(mem[sym['packed_case']&4095:(sym['packed_case']&4095)+2],'little'),stderr=run.stderr))
regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_native_ram_layout.h').read_text())]
report=dict(cases=49920,raw_backdrops=256,object_slots=25,canonical_fields=5,c_and_assembly_match=True,other_fields_and_reserved_bit_preserved=True,whole_ram_unchanged_outside_flags=True,zero_register_preserved=True,scenery_read_cases=16*sum(n for a,n,_ in regions if 0x1a00<=a<0x2000),scenery_matches_direct_ram_and_writes_nothing=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'packed-flags133-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
