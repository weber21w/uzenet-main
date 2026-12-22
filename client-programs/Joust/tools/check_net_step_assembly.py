"""AVR network step-dispatch parity over full frame/mode/clock ranges."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_net.c').read_text()
state=re.search(r'struct \{\n UnMinimal serial;.*?\} net __attribute__\(\(used,externally_visible\)\);',s,re.S)[0]
state='extern '+state.replace(' __attribute__((used,externally_visible))','')
body=re.search(r'static void complete_step\(void\)\{.*?\n\}',s,re.S)[0].replace('static void complete_step','__attribute__((noinline)) void RefStep')
now=re.search(r'static u16 now\(void\)\{[^\n]+\}',s)[0]
ref=b/'net_step_reference.c';ref.write_text('#include "joust_net.h"\n#include "un_minimal.h"\n'+state+'\nextern u8 joust_network_phase,joust_frontend_mode;\nextern u16 joust_network_frame,GetVsyncCounter(void);\n'+now+'\n'+body+'\n')
elf=b/'net_step_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-DWITH_UZENET=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(ROOT/'firmware-client/client'),'-I'+str(ROOT/'firmware-client/include'),str(ROOT/'tests/native_net_step_avr.c'),str(ref),str(ROOT/'tools/native_net_step_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['step_result']),'critical',str(dump),str(sym['step_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.returncode,run.stderr,dump.read_bytes()[sym['step_error']&4095] if dump.exists() else 'no SRAM dump')
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==393216,timing
report=dict(cases=393216,timing=timing,all_frame_words=True,all_frontend_mode_bytes=True,all_clock_words=True,hash_every_64=True,hash_priority_over_menu=True,hash_setup_before_clock=True,exact_clock_calls=True,caller_clobbers=True,callback_mutations=True,zero_register=True,exact_network_state=True,frame_and_mode_unchanged=True)
(b/'net-step100-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
