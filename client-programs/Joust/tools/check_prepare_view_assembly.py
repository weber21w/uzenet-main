"""AVR parity for counter reset, post-reset mode decision and seed callbacks."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'joust_native.c').read_text()
start=s.index('__attribute__((noinline, used, externally_visible)) void joust_native_build_view(')
body=s[start:s.index('\n#endif\n\nstatic void WaitFreshVsync',start)].replace('joust_native_build_view','RefPrepare')
seed=s[s.index('__attribute__((noinline,used,externally_visible)) void JoustSeedBackground'):s.index('\n#endif',s.index('__attribute__((noinline,used,externally_visible)) void JoustSeedBackground'))].replace('JoustSeedBackground','RefSeed').replace('mark_background','JoustMarkBackgroundTile').replace('mark_shake','JoustMarkShakeSpan')
prefix='''#include <string.h>
#include "joust7800_types.h"
extern u8 joust_native_cell_count,joust_native_sprite_overflow,planned_blits,joust_native_rejected[3],joust_frontend_mode,joust_native_tile_scratch[MAP_BYTES];
extern u16 joust_native_admitted_birds,planned_work;
#define sprite_count joust_native_cell_count
#define admitted_birds joust_native_admitted_birds
#define tile_map joust_native_tile_scratch
extern void JoustObjectPlanReset(void),JoustPlanObjects(void);
extern void JoustView_VisitBackgroundPatches(void (*)(void *,u8,u8,u8),void *);
extern void JoustView_VisitShakeSpans(void (*)(void *,u8,u8,u8,s8),void *);
extern void JoustMarkBackgroundTile(void *,u8,u8,u8),JoustMarkShakeSpan(void *,u8,u8,u8,s8);
static bool JoustFrontend_Title(void){return !(joust_frontend_mode==2 || joust_frontend_mode==3 || joust_frontend_mode==5);}
'''
ref=b/'prepare_view_reference.c';ref.write_text(prefix+body+'\n'+seed)
reports=[]
for lines in (176,184,224):
 count=(20*((lines+7)//8)+7)//8
 elf=b/f'prepare_view_check{lines}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_DIRECT_OBJECTS=1',f'-DFRAME_LINES={lines}',f'-DMAP_BYTES={count}','-I'+str(ROOT/'include')]
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_prepare_view_avr.c'),str(ref),str(ROOT/'tools/native_prepare_view_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['prepare_result']),'critical',str(dump),str(sym['prepare_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(lines,run.returncode,run.stderr,dump.read_bytes()[sym['prepare_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==65792,timing;reports.append(dict(lines=lines,bitmap_bytes=count,timing=timing))
report=dict(cases=197376,profiles=reports,all_initial_and_post_reset_mode_pairs=True,counters_and_bitmap_reset_before_callback=True,bitmap_guards_intact=True,plan_reset_runs_in_title_modes=True,mode_decision_after_reset=True,only_game_pause_demo_plan=True,seed_callback_order_and_arguments=True,null_seed_contexts=True,caller_clobbers=True,zero_register=True,exact_final_state=True)
(b/'prepare-view93-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
