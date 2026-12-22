"""Six-byte background adapters against retained full-frame C adapters."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
clear=s[s.index('void JoustView_ClearFrame('):s.index('void JoustView_BuildMode3LikeFrame(')].replace('JoustView_ClearFrame','RefClearFrame')
start=s.index('void JoustView_VisitBackground(')
body=s[start:].rsplit('\n#endif',1)[0].replace('JoustView_VisitBackgroundSpans','RefBackgroundSpans').replace('JoustView_VisitBackground','RefBackground').replace('JoustView_ClearFrame','RefClearFrame')
prefix='#include <string.h>\n#include "joust7800_view.h"\nextern const u8 *const JoustView_StaticTables[];\nextern void JoustView_StaticTiles(JoustViewFrame *,const u8 *const *);\nstatic void build_static_tiles(JoustViewFrame *f){JoustView_StaticTiles(f,JoustView_StaticTables);}\n'
ref=b/'view_background_frame_reference.c';ref.write_text(prefix+clear+body)
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'generated',ROOT/'default/native/kernel')]
actual=b/'actual_static.o'
subprocess.run(['avr-gcc',*flags,'-DJoustView_StaticTiles=ActualStatic','-c',str(ROOT/'tools/native_view_static_avr.S'),'-o',str(actual)],check=True)
runs=[]
for guarded in range(2):
 elf=b/f'view_background_frame_check{guarded}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 extra=['-DJOUST_BACKGROUND_FRAME_GUARDS=1'] if guarded else []
 sources=[ROOT/'tests/native_view_background_frame_avr.c',ref,ROOT/'src/ram.c',ROOT/'default/native/kernel/joust_ram_translate.S',actual]
 sources += [ROOT/'tools'/f'native_view_{name}_avr.S' for name in ('background_frame','background','bridge','messages')]
 subprocess.run(['avr-gcc',*flags,*extra,*map(str,sources),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['background_frame_result']),'critical',str(dump),str(sym['background_frame_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(guarded,run.returncode,run.stderr,dump.read_bytes()[sym['background_frame_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==8192,timing;runs.append(timing)
report=dict(cases=16384,production_cases=8192,guarded_cases=8192,production_timing=runs[0],guarded_timing=runs[1],frame_bytes=6,world_frame_bytes=13,exact_prefix_initialization=True,both_entrypoints=True,real_static_patch_and_message_assembly=True,null_callbacks_and_contexts=True,span_callback_unused=True,callback_ram_mutation=True,caller_clobbers=True,zero_register=True,sampled_ram_checksum=True,exact_order_and_tiles=True,frame_guards_intact=True)
(b/'view-background-frame92-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
