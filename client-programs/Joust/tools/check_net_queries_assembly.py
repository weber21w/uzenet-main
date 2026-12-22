"""AVR network-query parity over all raw phase/flag and pending/length pairs."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_net.c').read_text()
state=re.search(r'struct \{\n UnMinimal serial;.*?\} net __attribute__\(\(used,externally_visible\)\);',s,re.S)[0]
state='extern '+state.replace(' __attribute__((used,externally_visible))','')
phase=re.search(r'__attribute__\(\(noinline\)\) u8 JoustNet_Phase\(void\)\{[^\n]+\}',s)[0].replace('JoustNet_Phase','RefPhase')
playing=re.search(r'__attribute__\(\(noinline\)\) bool JoustNet_Playing\(void\)\{.*?\n\}',s,re.S)[0].replace('JoustNet_Playing','RefPlaying')
idle=re.search(r'static __attribute__\(\(noinline\)\) bool idle\(void\)\{[^\n]+\}',s)[0]
ref=b/'net_queries_reference.c';ref.write_text('#include "joust_net.h"\n#include "un_minimal.h"\n'+state+'\nextern u8 joust_network_phase;\n#define SC_ONLY 8u\n'+idle+'\n'+phase+'\n'+playing+'\n')
elf=b/'net_queries_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DWITH_UZENET=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_queries_avr.c'),str(ref),str(ROOT/'tools/native_net_queries_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['query_result']),'critical',str(dump),str(sym['query_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.returncode,run.stderr,dump.read_bytes()[sym['query_error']&4095] if dump.exists() else 'no SRAM dump')
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==132096,timing
report=dict(cases=132096,playing_cases=65536,phase_cases=66560,timing=timing,all_phase_bytes=True,all_score_flags=True,all_pending_length_pairs=True,state_unchanged=True,canonical_bool=True,zero_register=True)
(b/'net-queries98-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
