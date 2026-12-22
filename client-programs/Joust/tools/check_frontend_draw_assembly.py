"""Exact tile/callback/state parity for native menus against retained C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_frontend.c').read_text()
def body(name):
 matches=list(re.finditer(r'\bvoid '+name+r'\(',s));m=matches[-1];start=s.index('{',m.start());end=start+1;depth=1
 while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[m.start():end]
code='\n'.join(body(n) for n in ('text','draw_skill','JoustFrontend_BootError','JoustFrontend_Draw'))
code=code.replace('JoustFrontend_BootError','RefBoot').replace('JoustFrontend_Draw','RefDraw')
online=body('JoustFrontend_DrawOnline')
header='''#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust7800_flash.h"
#include "joust7800_view.h"
#include <avr/pgmspace.h>
#define JOUST_PSTR(s) PSTR(s)
extern u8 JoustFrontendGlyph(u8),*JoustLocalScores_Workspace(void);
#define glyph JoustFrontendGlyph
'''
ref=b/'draw_reference.c';ref.write_text(header+code+'\n#if WITH_UZENET && JOUST_ONLINE_LEADERBOARD_UI\n'+online+'\n#endif\n')
reports=[]
for online_ui in (0,1):
 for net in (0,1):
  elf=b/f'draw_check_{net}_{online_ui}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
  subprocess.run(['avr-gcc','-mmcu=atmega644','-Os',f'-DWITH_UZENET={net}',f'-DJOUST_ONLINE_LEADERBOARD_UI={online_ui}','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),str(ROOT/'tests/native_frontend_draw_avr.c'),str(ref),str(ROOT/'tools/native_frontend_draw_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
  subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
  sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
  run=subprocess.run([str(a.runner),str(hx),str(sym['draw_result']),'critical',str(dump),str(sym['draw_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
  if run.returncode and dump.exists():
   data=dump.read_bytes();case=int.from_bytes(data[sym['draw_case']&4095:(sym['draw_case']&4095)+2],'little');err=data[sym['draw_error']&4095]
   raise AssertionError((net,online_ui,case,err,run.stderr))
  assert run.returncode==0,run.stderr
  timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==1920
  reports.append(dict(with_uzenet=net,online_ui=online_ui,cases=1920,timing=timing))
report=dict(cases=sum(r['cases'] for r in reports),full_ram_matches=True,ordered_tile_callbacks=True,callback_arguments=True,clobbered_callers=True,zero_register=True,state_matches=True,profiles=reports)
(b/'draw109-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
