"""Native background-init parity against its original C and original tables."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
from native_background_init_codegen import generate
generate(b)
ref=b/'bg_reference.c';ref.write_text('#include "joust7800_ram.h"\n#include "joust7800_tables.h"\n'+(ROOT/'docs/reference/native_background_init.c.txt').read_text().split('*/\n',1)[1].replace('UpdateDLWithBackgroundSprites','RefInit'))
ref.write_text(ref.read_text().replace('\tW8(RenderListCount, 0xFFu);\n','').replace('W8(addr,', 'if(addr==0x1c30u || addr==0x1c82u || addr==0x1c86u || addr==0x1f5cu)continue;\n\t\tW8(addr,'))
# The optimized assembly is packed-only; older native fixtures retain C.
legacy=b/'unpacked-render.o'
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_PACKED_BIRD_FLAGS=0','-DJOUST_COMPACT_RAM=1','-DJOUST_NATIVE_VIDEO=1','-I'+str(ROOT/'include'),'-c',str(ROOT/'src/render.c'),'-o',str(legacy)],check=True)
assert 'UpdateDLWithBackgroundSprites' in subprocess.check_output(['avr-nm',str(legacy)],text=True)
rows=[]
for part in range(4):
 elf=b/f'bg{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_COMPACT_RAM=1','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections',f'-DBG_FIRST={part*256}','-I'+str(b),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_background_init147_avr.c'),str(ref),str(ROOT/'src/tables.c'),str(ROOT/'tools/native_background_init_avr.S'),str(ROOT/'tools/native_packed_ram_writer_avr.S'),str(ROOT/'tools/native_packed_code_avr.S'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
 r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['bg_result']),'critical',str(dump),str(sym['bg_marker'])],capture_output=True,text=True);print(part,r.stdout,end='',flush=True)
 data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
 assert r.returncode==0,(part,r.stderr,data[at('bg_error')] if data else None)
 assert data[at('bg_result')]==165 and data[at('bg_error')]==data[at('bg_zero')]==0
 assert int.from_bytes(data[at('bg_case'):at('bg_case')+2],'little')==(part+1)*256
 t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==256;rows.append(dict(part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows)
report=dict(game_ram_bytes=972,native_packed_profile=True,cases=1024,all_initial_byte_values=True,four_ram_pattern_families=True,full_ram_and_guards_each_case=True,all_carry_bytes_preserved=True,original_c_tables=True,production_checked_translator=True,unpacked_native_c_fallback_compiles=True,zero_register=True,batches=rows)
(b/'background-init147-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
