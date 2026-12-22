"""AVR packed-code parity, all defined types, byte values and neighbor bits."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'include/joust7800_packed_flags.h').read_text()
read=re.search(r'static inline u8 JoustPackedReadCode\(u8 code\)\{.*?\n\}',s,re.S)[0].replace('static inline','__attribute__((noinline))').replace('JoustPackedReadCode','RefRead')
write=re.search(r'static inline void JoustPackedWriteCode\(u8 code,u8 value\)\{.*?\n\}',s,re.S)[0].replace('static inline','__attribute__((noinline))').replace('JoustPackedWriteCode','RefWrite')
ref=b/'packed_code_reference.c';ref.write_text('#include "joust7800_ram.h"\n'+read+'\n'+write+'\n')
common=['-mmcu=atmega644','-Os','-fshort-enums','-fno-inline-small-functions','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_COMPACT_RAM=1','-DJOUST_NATIVE_VIDEO=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(ROOT/'default/native/kernel')]
profiles=[]
for kind in range(8):
 elf=b/f'packed_code{kind}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc',*common,f'-DPACKED_TEST_TYPE={kind}',str(ROOT/'tests/native_packed_code_avr.c'),str(ref),str(ROOT/'tools/native_packed_code_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['packed_result']),'critical',str(dump),str(sym['packed_marker'])],capture_output=True,text=True);print(kind,run.stdout,end='',flush=True)
 assert run.returncode==0,(kind,run.returncode,run.stderr,dump.read_bytes()[sym['packed_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(44800 if not kind else 65536),timing
 profiles.append(dict(type=kind,timing=timing))
report=dict(cases=sum(x['timing']['cases'] for x in profiles),profiles=profiles,all_defined_code_bytes=True,all_flag_bytes=True,all_write_value_bytes=True,all_25_slots=True,unused_slots_excluded=True,neighbor_bits_preserved=True,noncanonical_direction_two_preserved=True,ram_canaries=True,zero_register=True,type_zero_undefined_in_C=True)
assert report['cases']==503552
(b/'packed-code133-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
