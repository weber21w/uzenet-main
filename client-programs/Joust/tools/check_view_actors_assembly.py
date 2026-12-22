"""Pterry and egg/rider descriptor traversal compared to retained native C."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--runner',type=Path);args=p.parse_args()
b=args.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
s=(ROOT/'src/view_tilesprites.c').read_text()
prefix=s[:s.index('static void put_tile(')].replace('#include "../generated/joust_rom_platforms.h"','')
pixel=s[s.index('static void add_pixel_sprite('):s.index('/* AVR has no semantic frame cache.')]
macro=s[s.index('#define add_sprite_ext(frame,type,obj,'):s.index('\n#endif',s.index('#define add_sprite_ext(frame,type,obj,'))]
bodies=[]
for original,name in [('build_pterry_sprites','RefPterries'),('build_egg_and_rider_sprites','RefEggRiders')]:
    start=s.index('static void '+original+'(')
    bodies.append(s[start:s.index('\n#endif',start)].replace('static void '+original,'void __attribute__((noinline)) '+name))
ref=b/'view_actors_reference.c';ref.write_text(prefix+pixel+macro+'\n'+'\n'.join(bodies)+'\n')
elf=b/'view_actors_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_USE_7800_HSC=0']
flags+=['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'tools',ROOT/'default/native/kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_view_actors_avr.c'),str(ref),str(ROOT/'src/ram.c'),str(ROOT/'default/native/kernel/joust_ram_translate.S'),str(ROOT/'tools/native_view_birds_avr.S'),str(ROOT/'tools/native_view_actors_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(args.runner or b/'video_check'),str(hexfile),str(sym['view_actors_result']),'critical',str(dump),str(sym['view_actors_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
    assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
    mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['view_actors_error']&4095],case=int.from_bytes(mem[sym['view_actors_case']&4095:(sym['view_actors_case']&4095)+4],'little'),stderr=run.stderr))
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==17152,timing
report=dict(cases=timing['cases'],timing=timing,all_state_bytes=True,all_rotation_bytes=True,ninth_bit_rotation_sums=True,all_animation_and_coordinate_bytes=True,reverse_and_rotating_order=True,all_room_stop_points=True,rotation_mutated_during_room_callback=True,eggs_hatching_shells_and_standing_riders=True,shell_then_rider_order=True,wrapped_zone_y_and_clamped_egg_y=True,initial_counts=[0,1,62,63,64,65,255],sink_null=True,callback_descriptor_order_and_frame_counts_match=True,caller_clobbers=True,gameplay_ram_unchanged=True,zero_register_preserved=True)
(b/'view-actors84-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
