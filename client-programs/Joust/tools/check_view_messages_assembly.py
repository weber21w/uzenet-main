"""Compare native message glyph traversal with retained C on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','')
tile=s[s.index('static void put_tile('):s.index('static void fill_tile_span(')]
glyph=s[s.index('static u8 view_tile_from_hud_char('):s.index('static void build_score_hud_tiles(')]
start=s.index('static void build_message_glyph_tiles(')
body=s[start:s.index('\n#endif',start)].replace('static void build_message_glyph_tiles','void __attribute__((noinline)) RefMessages')
ref=b/'view_messages_reference.c';ref.write_text(prefix+tile+glyph+body)
flags=['-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel')]
shards=[]
for shard in range(4):
 elf=b/f'view_messages_check{shard}.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 extra=[f'-DGATE_BEGIN={shard*64}',f'-DGATE_END={(shard+1)*64}',f'-DGLYPH_CASES={int(shard==0)}']
 subprocess.run(['avr-gcc',*flags,*extra,str(ROOT/'tests/native_view_messages_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_messages_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(a.runner),str(hexfile),str(sym['messages_result']),'critical',str(dump),str(sym['messages_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 assert run.returncode==0,(shard,run.returncode,run.stderr,dump.read_bytes()[sym['messages_error']&4095] if dump.exists() else 'no SRAM dump')
 timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==(24576 if shard==0 else 16384),timing
 shards.append(timing)
timing={k:(max(s[k] for s in shards) if k.endswith('_max') else sum(s[k] for s in shards)) for k in shards[0]}
assert timing['cases']==73728,timing
report=dict(cases=73728,shards=shards,all_timer_pending_pairs=True,all_glyph_bytes=True,original_alphabet=True,spaces_transparent=True,invalid_glyphs_skipped=True,callback_mutation=True,sink_reloaded_per_glyph=True,null_sink_and_context=True,caller_clobbers=True,zero_register=True,full_frame_parity=True,sampled_full_ram_parity=True,exact_order_and_tiles=True,timing=timing)
(b/'view-messages90-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
