"""Compare native static tile traversal with retained C on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','#include "joust_rom_platforms.h"')
tile=s[s.index('static void put_tile('):s.index('static void fill_tile_span(')]
start=s.index('static void build_static_tiles(',s.index('#else',s.index('extern void JoustView_StaticTiles')))
body=s[start:s.index('\n#endif',start)]
# The first endif belongs to the portable-only lava call; retain the native tail.
end=s.index('\n#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_VIEW_BIRDS_REFERENCE)',start)
body=s[start:end].rsplit('\n#endif',1)[0].replace('static void build_static_tiles','void __attribute__((noinline)) RefStatic').replace('build_message_glyph_tiles','JoustView_MessageGlyphs')
patch='static void patch_tile(void *ctx,u8 x,u8 y,u8 tile){put_tile(ctx,x,y,tile);}\n'
stubs='extern void JoustView_MessageGlyphs(JoustViewFrame *);\nstatic void build_score_hud_tiles(JoustViewFrame *f){(void)f;}\n'
ref=b/'view_static_reference.c';ref.write_text(prefix+tile+patch+stubs+body)
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'generated',ROOT/'default/native/kernel')]
shards=[]
for shard in range(8):
 elf=b/f'view_static_check{shard}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 extra=[f'-DSTATE_BEGIN={shard*32}',f'-DSTATE_END={(shard+1)*32}',f'-DMUTATION_CASES={int(shard==0)}']
 subprocess.run(['avr-gcc',*flags,*extra,str(ROOT/'tests/native_view_static_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_static_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['static_result']),'critical',str(dump),str(sym['static_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(shard,run.returncode,run.stderr,dump.read_bytes()[sym['static_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(12288 if shard==0 else 8192),timing
 shards.append(timing)
timing={k:(max(s[k] for s in shards) if k.endswith('_max') else sum(s[k] for s in shards)) for k in shards[0]};assert timing['cases']==69632
report=dict(cases=69632,shards=shards,all_presence_state_byte_pairs=True,presence_snapshotted=True,shake_states_live=True,high_state_bits_masked=True,platform_zero_cells_skipped=True,base_zero_cells_emitted=True,callback_mutation=True,sink_reloaded_per_tile=True,null_sink_and_context=True,clipping_includes_row23=True,caller_clobbers=True,zero_register=True,full_frame_parity=True,sampled_full_ram_parity=True,patches_then_messages=True,exact_order_and_tiles=True,timing=timing)
(b/'view-static91-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
