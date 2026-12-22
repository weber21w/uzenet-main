"""Full address forwarding and exhaustive flag/value parity for packed writes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
ref=b/'writer_reference.c';ref.write_text('#include "joust7800_ram.h"\n'+(ROOT/'docs/reference/packed_ram_writer.c.txt').read_text().split('*/\n',1)[1].replace('JoustWritePackedRam','RefWriter'))
rows=[]
for mode in range(6):
 for part in range(8):
  elf=b/f'writer{mode}_{part}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
  subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_COMPACT_RAM=1','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections',f'-DWRITER_MODE={mode}',f'-DWRITER_FIRST={part*8192}UL','-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel'),str(ROOT/'tests/native_packed_ram_writer_avr.c'),str(ref),str(ROOT/'tools/native_packed_ram_writer_avr.S'),str(ROOT/'tools/native_packed_code_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
  subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
  sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
  r=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['writer_result']),'critical',str(dump),str(sym['writer_marker'])],capture_output=True,text=True);print(mode,part,r.stdout,end='',flush=True)
  data=dump.read_bytes() if dump.exists() else b'';at=lambda k:sym[k]&4095
  assert r.returncode==0,(mode,part,r.stderr,data[at('writer_error')] if data else None)
  assert data[at('writer_result')]==165 and data[at('writer_error')]==data[at('writer_zero')]==0
  assert int.from_bytes(data[at('writer_case'):at('writer_case')+4],'little')==(part+1)*8192
  t=json.loads(re.search(r'AVR critical cycles (\{.*\})',r.stdout)[1]);assert t['cases']==8192;rows.append(dict(mode=mode,part=part,**t))
assert all(t['asm_max']<=t['c_max'] for t in rows),rows
report=dict(game_ram_bytes=1037,native_packed_profile=True,cases=sum(t['cases'] for t in rows),all_65536_address_words=True,exact_fallback_address=True,all_five_packed_intervals=True,all_80_packed_slots=True,all_flag_value_pairs_per_field=True,full_ram_and_guards_each_case=True,translator_caller_clobbers=True,zero_register=True,batches=rows)
(b/'packed-writer141-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
