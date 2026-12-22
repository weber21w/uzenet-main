"""Exhaust packed footstep index storage and its existing timer alias."""
from pathlib import Path
import argparse,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1',*['-I'+str(p) for p in [ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel']]]
(out/'ram_fixture.c').write_text((ROOT/'src/ram.c').read_text().replace('u8 ram[JOUST7800_RAM_SIZE];','struct {u8 before;u8 data[JOUST7800_RAM_SIZE];u8 after;} storage __attribute__((nocommon));\n__asm__(".global ram\\n.set ram,storage+1\\n");'))
(out/'macros.S').write_text('''#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.text
.global foot_macro_store,foot_macro_read
foot_macro_store:
 ldi r30,lo8(ram+JO_FootstepPackedFlags)
 ldi r31,hi8(ram+JO_FootstepPackedFlags)
 add r30,r24
 adc r31,r1
 JP_STORE r22,0x4005
 mov r24,r22
 ret
foot_macro_read:
 ldi r30,lo8(ram+JO_FootstepPackedFlags)
 ldi r31,hi8(ram+JO_FootstepPackedFlags)
 add r30,r24
 adc r31,r1
 JP_LOAD r24,0x4005
 ret
''')
rows=[]
for mode in range(5):
 for first in range(0,256,64):
  elf=out/f'foot{mode}_{first}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
  subprocess.run(['avr-gcc',*flags,f'-DFOOT_MODE={mode}',f'-DFOOT_FIRST={first}',str(ROOT/'tests/native_foot_index146_avr.c'),str(out/'ram_fixture.c'),str(out/'macros.S'),str(ROOT/'tools/native_packed_code_avr.S'),str(ROOT/'tools/native_packed_ram_writer_avr.S'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
  subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
  sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
  run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['foot_result']),'critical',str(dump)],capture_output=True,text=True)
  assert run.returncode==0,(mode,first,run.stdout,run.stderr)
  data=dump.read_bytes();at=lambda name:sym[name]&4095
  count=int.from_bytes(data[at('foot_cases'):at('foot_cases')+4],'little')
  assert data[at('foot_result')]==165 and data[at('foot_error')]==0 and count==5120+(2560 if mode==0 and first==0 else 0)
  assert data[at('storage')]==data[(at('storage')+989)&4095]==0
  rows.append(dict(mode=mode,first=first,cases=count));print(mode,first,count,flush=True)
report=dict(cases=sum(row['cases'] for row in rows),initial_patterns=256,slots=10,values=8,access_paths=5,all_raw_macro_values=True,full_physical_ram_compared=True,neighboring_air_direction_preserved=True,index10_timer0_alias_preserved=True,guards=True,zero_register=True,batches=rows)
assert report['cases']==104960
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
