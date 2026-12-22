"""Full-RAM/state/callback parity for the standalone menu gate on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_frontend.c').read_text();start=s.index('bool FrontendFrameGate(void)');end=s.index('{',start)+1;depth=1
while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
header='''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_uzebox_input.h"
#include "joust_net.h"
extern void JoustLocalScores_Load(void),JoustScoreEntryInput(u8),JoustFrontendEnterPlayer(u8);
#define paused_lo R8(MenuResetTimer)
#define paused_hi R8(MenuSelectDebounceTimer)
static void show_scores(void){JoustLocalScores_Load();joust_frontend_mode=JHIGH;W8(MenuResetTimer,R8(TimerHi)+3);}
'''
ref=b/'gate_reference.c';ref.write_text(header+s[start:end].replace('FrontendFrameGate','RefGate')+'\n')
reports=[]
for online in (0,1):
 for net in (0,1):
  stem=f'gate_check_{net}_{online}';elf=b/(stem+'.elf');hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
  subprocess.run(['avr-gcc','-mmcu=atmega644','-Os',f'-DWITH_UZENET={net}',f'-DJOUST_ONLINE_LEADERBOARD_UI={online}','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_frontend_gate_avr.c'),str(ref),str(ROOT/'tools/native_frontend_gate_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
  subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
  sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
  run=subprocess.run([str(a.runner),str(hx),str(sym['gate_result']),'critical',str(dump),str(sym['gate_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
  assert run.returncode==0,(net,online,run.stderr,int.from_bytes(dump.read_bytes()[sym['gate_case']&4095:(sym['gate_case']&4095)+2],'little') if dump.exists() else None)
  timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==16384
  reports.append(dict(with_uzenet=net,online_ui=online,cases=16384,timing=timing))
report=dict(cases=sum(r['cases'] for r in reports),full_ram_matches=True,callback_order=True,callback_arguments=True,clobbered_callers=True,zero_register=True,state_and_edge_matches=True,profiles=reports)
(b/'gate107-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

