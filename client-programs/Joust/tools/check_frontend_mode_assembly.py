"""Exhaustive AVR predicate parity, including canonical bool return bytes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_frontend.c').read_text()
body=re.search(r'__attribute__\(\(noinline\)\) bool FrontendIsGameMode\(void\)\{[^\n]+\}',s)[0].replace('FrontendIsGameMode','RefMode')
ref=b/'frontend_mode_reference.c';ref.write_text('#include "joust_frontend.h"\n'+body+'\n')
elf=b/'frontend_mode_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_frontend_mode_avr.c'),str(ref),str(ROOT/'tools/native_frontend_mode_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['mode_result']),'critical',str(dump),str(sym['mode_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.returncode,run.stderr,dump.read_bytes()[sym['mode_error']&4095] if dump.exists() else 'no SRAM dump')
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==256,timing
report=dict(cases=256,timing=timing,all_mode_bytes=True,only_game_pause_demo=True,canonical_bool=True,high_return_byte_zero=True,zero_register=True,mode_unchanged=True)
(b/'frontend-mode97-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
