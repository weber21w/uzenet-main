"""AVR frame and attract-start ordering against retained C, with hostile callbacks."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
def body(path,name):
 s=path.read_text();m=re.search(r'void '+name+r'\(void\)\s*\{',s);end=m.end();depth=1
 while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[m.start():end]
ref=b/'frame_reference.c';ref.write_text('#include "joust7800_game.h"\n#include "joust7800_ram.h"\n#include "joust_frontend.h"\nextern bool ProcessGameEndingDelay(void);\n'+body(ROOT/'src/game.c','Frame').replace('Frame(void)','RefFrame(void)')+'\n'+body(ROOT/'joust_frontend.c','JoustFrontend_StartDemo').replace('JoustFrontend_StartDemo','RefDemo')+'\n')
elf=b/'frame_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_frame_avr.c'),str(ref),str(ROOT/'tools/native_frame_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hx),str(sym['frame_result']),'critical',str(dump),str(sym['frame_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,int.from_bytes(dump.read_bytes()[sym['frame_case']&4095:(sym['frame_case']&4095)+2],'little') if dump.exists() else None)
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==1024
report=dict(cases=1024,frame_cases=512,demo_cases=512,full_ram_matches=True,callback_order=True,clobbered_callers=True,zero_register=True,timing=timing)
(b/'frame104-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
