"""Exhaustive AVR wave-bit isolation through macro, encoded, logical and C APIs."""
from pathlib import Path
import argparse,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1','-I'+str(ROOT/'include'),'-I'+str(ROOT/'tools'),'-I'+str(ROOT/'default/native/kernel')]
source=(ROOT/'src/ram.c').read_text().replace('u8 ram[JOUST7800_RAM_SIZE];','struct {u8 before;u8 data[JOUST7800_RAM_SIZE];u8 after;} storage __attribute__((nocommon));\n__asm__(".global ram\\n.set ram,storage+1\\n");')
(out/'ram_fixture.c').write_text(source)
assembly='#include "joust_asm_offsets.h"\n#include "native_wave_flags_avr.inc"\n.text\n.global flag_macro_store,flag_macro_read,flag_reset\nflag_macro_store:\n'
for bit in range(8):
 assembly+=f' cpi r24,{bit}\n brne .Lstore_next{bit}\n JW_STORE r22,0x4100+{bit}\n mov r24,r22\n ret\n.Lstore_next{bit}:\n'
assembly+=' ret\nflag_macro_read:\n'
for bit in range(8):assembly+=f' cpi r24,{bit}\n brne .Lread_next{bit}\n JW_LOAD r24,0x4100+{bit}\n ret\n.Lread_next{bit}:\n'
assembly+=' ret\nflag_reset:\n JW_RESET r18\n ret\n';(out/'macros.S').write_text(assembly)
elf=out/'flags.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_wave_flags145_avr.c'),str(out/'ram_fixture.c'),str(out/'macros.S'),str(ROOT/'tools/native_packed_code_avr.S'),str(ROOT/'tools/native_packed_ram_writer_avr.S'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['flag_result']),'critical',str(dump)],capture_output=True,text=True)
data=dump.read_bytes();at=lambda name:sym[name]&4095
assert run.returncode==0,(run.stderr,data[at('flag_error')],int.from_bytes(data[at('flag_cases'):at('flag_cases')+4],'little'))
assert data[at('flag_result')]==165 and data[at('flag_error')]==0
assert int.from_bytes(data[at('flag_cases'):at('flag_cases')+4],'little')==22784
assert data[at('storage')]==data[(at('storage')+999)&4095]==0
report=dict(cases=22784,initial_patterns=256,flags=8,access_paths=5,all_raw_macro_values=True,reset_preserves_egg_bit=True,full_physical_ram_compared=True,guards=True,zero_register=True)
(out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
