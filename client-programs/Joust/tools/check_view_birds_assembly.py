"""Native bird traversal against the retained C descriptor/callback behavior."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--runner',type=Path);args=p.parse_args()
b=args.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','')
pixel=s[s.index('static void add_pixel_sprite('):s.index('/* AVR has no semantic frame cache.')]
macro=s[s.index('#define add_sprite_ext(frame,type,obj,'):s.index('\n#endif',s.index('#define add_sprite_ext(frame,type,obj,'))]
start=s.index('static void build_bird_range(')
body=s[start:s.index('\n#endif',start)].replace('static void build_bird_range','void __attribute__((noinline)) RefBirdRange')
ref=b/'view_birds_reference.c';ref.write_text(prefix+pixel+macro+'\n'+body+'\n')
elf=b/'view_birds_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_view_birds_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_birds_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(args.runner or b/'video_check'),str(hexfile),str(sym['view_birds_result']),'critical',str(dump),str(sym['view_birds_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
    assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
    mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['view_birds_error']&4095],case=int.from_bytes(mem[sym['view_birds_case']&4095:(sym['view_birds_case']&4095)+4],'little'),stderr=run.stderr))
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==16304,timing
report=dict(cases=timing['cases'],timing=timing,all_state_bytes=True,all_animation_and_coordinate_bytes=True,all_valid_ranges=True,all_eight_rotation_starts=True,player_occupied_riderless_order=True,null_and_stopping_room_callbacks=True,spawn_feet_and_riders=True,initial_counts=[0,1,62,63,64,65,255],all_player_ink_bytes=True,sink_null=True,callback_descriptor_order_and_frame_counts_match=True,caller_clobbers=True,gameplay_ram_unchanged=True,zero_register_preserved=True)
(b/'view-birds83-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
