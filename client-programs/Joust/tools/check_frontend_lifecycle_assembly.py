"""Compare complete frontend lifecycle transitions against retained C on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_frontend.c').read_text()
names={'record_score':'RefRecord','ClearScores':'RefClear','DisplayGameOptions':'RefOptions','AttractModeMain':'RefAttract','StartNewGameFromMenu':'RefNew','StartGameInDemoMode':'RefDemo','JoustFrontendEnterPlayer':'RefEnter','JoustFrontend_JoinPlayer2':'RefJoin'}
bodies=[]
for name in names:
 m=re.search(r'\b(?:void|u8|bool) '+name+r'\([^)]*\)\s*\{',s);end=m.end();depth=1
 while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
 bodies.append(s[m.start():end])
code='\n'.join(bodies)
for old,new in names.items():code=re.sub(r'\b'+old+r'\b',new,code)
header='''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include <string.h>
extern u8 JoustLocalScores_Record(u8),RefRecord(u8);
extern void JoustScoreNextInitials(void),RefClear(void),RefOptions(void),RefAttract(void),RefNew(void),RefDemo(void),RefEnter(u8);
#define paused_lo R8(MenuResetTimer)
#define paused_hi R8(MenuSelectDebounceTimer)
'''
ref=b/'lifecycle_reference.c';ref.write_text(header+code+'\n')
reports=[]
for net in (0,1):
 elf=b/f'lifecycle_check_{net}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os',f'-DWITH_UZENET={net}','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_frontend_lifecycle_avr.c'),str(ref),str(ROOT/'tools/native_frontend_lifecycle_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hx),str(sym['life_result']),'critical',str(dump),str(sym['life_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(net,run.stderr,int.from_bytes(dump.read_bytes()[sym['life_case']&4095:(sym['life_case']&4095)+2],'little') if dump.exists() else None)
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==8192
 reports.append(dict(with_uzenet=net,cases=8192,timing=timing))
report=dict(cases=sum(r['cases'] for r in reports),full_ram_matches=True,callback_order=True,callback_arguments=True,clobbered_callers=True,zero_register=True,state_and_edge_matches=True,profiles=reports)
(b/'lifecycle108-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
