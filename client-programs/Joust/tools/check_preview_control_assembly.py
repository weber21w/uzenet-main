"""Prediction orchestration parity: all game RAM, poses, motion, carry and ABI."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args();b=a.build_dir
s=(ROOT/'joust_prediction.c').read_text()
def body(name):
 m=re.search(r'\b(?:void|bool) '+name+r'\([^)]*\)\s*\{',s);end=m.end();depth=1
 while depth:depth+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[m.start():end]
header='''#include "joust_prediction.h"
#include "joust_frontend.h"
#include "joust_net.h"
#include "joust_uzebox_input.h"
#include "joust7800_ram.h"
#include "joust7800_consts.h"
'''
step=body('clear_skid')+'\n'+body('correction')+'\n'+body('platforms')+'\n'+body('JoustPreview_Step').replace('JoustPreview_Step','RefStep')
build=re.sub(r'#ifdef __AVR__.*?#endif','',body('JoustPreview_Build'),flags=re.S).replace('JoustPreview_Build','RefBuild')
reports=[]
for mode,net in (('build',0),('build',1),('step',1),('real',1)):
 ref=b/f'preview_{mode}_reference.c';ref.write_text(header+(build if mode=='build' else step)+'\n')
 elf=b/f'preview_control_{mode}_{net}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os',f'-DWITH_UZENET={net}',f'-DJOUST_PREVIEW_{("step" if mode=="real" else mode).upper()}_TEST=1','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT),'-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),*(['-DJOUST_PREVIEW_REAL_LEAVES=1'] if mode=='real' else []),str(ROOT/'tests/native_preview_control_avr.c'),str(ref),str(ROOT/'tools/native_prediction_control_avr.S'),*([str(ROOT/'tools/native_prediction_avr.S'),str(ROOT/'tools/native_prediction_probe_avr.S'),str(ROOT/'src/tables.c')] if mode=='real' else []),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hx),str(sym['control_result']),'critical',str(dump),str(sym['control_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if run.returncode and dump.exists():
  data=dump.read_bytes();case=int.from_bytes(data[sym['control_case']&4095:(sym['control_case']&4095)+2],'little')
  raise AssertionError((mode,net,case,run.stderr))
 assert run.returncode==0,run.stderr
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==8192
 reports.append(dict(mode=mode,with_uzenet=net,cases=8192,timing=timing))
report=dict(cases=sum(r['cases'] for r in reports),full_ram_matches=True,guarded_motion_and_pose=True,ordered_callbacks=True,carry_preserved=True,zero_register=True,profiles=reports)
(b/'preview110-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
