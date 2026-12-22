"""Independent footprint bound and actual AVR atomic object-plan transactions."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--runner',type=Path)
args=p.parse_args();b=args.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
def xs(start,width):return {((start+x)&255)//8 for x in range(width) if ((start+x)&255)<160}
def ys(top,height):return {y//8 for y in range(top,top+height) if y<184}
def rect(xx,yy):return {20*y+x for y in yy for x in xx if not(y==21 and 4<=x<=15)}
max_cells=0;worst=None;cases=0
for direction in (0,1,255):
 dx=-1 if direction==255 else direction
 xx=[(xs((x-32-(8 if direction==255 else 0))&255,16),xs((x+dx-32)&255,8),xs((x-32+(direction==1))&255,8)) for x in range(256)]
 yy=[(ys(max(0,y-16),16),ys(max(0,y-15),8),ys(max(0,y-5),8)) for y in range(256)]
 for x,(body,rider,feet) in enumerate(xx):
  for y,(by,ry,fy) in enumerate(yy):
   footprint=rect(body,by)|rect(rider,ry)|rect(feet,fy);n=len(footprint);cases+=1
   if n>max_cells:max_cells=n;worst=[x,y,direction]
assert max_cells<=12,(max_cells,worst)
# Normal-state prediction has no spawn feet; matching rider/body poses are
# bounded by the same 16x16 body rectangle. Non-bird images are at most 16x16.
geometry=dict(canonical_bird_pose_cases=cases,full_rectangle_footprints=True,viewport_wrap_clamp_and_score_clip=True,max_cells=max_cells,worst=worst,delta_capacity=12,prediction_only_normal_state=True)
elf=b/'object_plan_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_DIRECT_OBJECTS=1','-DJOUST_NATIVE_VIDEO=1','-DWITH_UZENET=1','-DRAM_TILES_COUNT=54','-DFRAME_LINES=184','-DSCREEN_TILES_V=23']
flags+=['-I'+str(p) for p in (ROOT,ROOT/'include',ROOT/'tools')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_object_plan_avr.c'),str(ROOT/'tools/native_mark_cells_avr.S'),str(ROOT/'tools/native_draw_plan_avr.S'),str(ROOT/'tools/native_plan_sprite_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(args.runner or b/'video_check'),str(hexfile),str(sym['plan_result']),'critical',str(dump),str(sym['plan_marker'])],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['plan_error']&4095],case=int.from_bytes(mem[sym['plan_case']&4095:(sym['plan_case']&4095)+4],'little'),stderr=run.stderr))
mem=dump.read_bytes();count=int.from_bytes(mem[sym['plan_case']&4095:(sym['plan_case']&4095)+4],'little')
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1])
assert timing['cases']==count
report=dict(cases=count,transactions=count*2,timing=timing,geometry=geometry,independent_occupancy_model=True,C_and_assembly_checked=True,workspace_scenarios=2,borrowed_tail_detached_before_write=True,workspace_pixels_and_guards_untouched=True,all_quadrant_masks=True,reused_cells=True,budget_boundary_65_66=True,line_counts=[0,65,66,255],time_rejection_preserves_traversal=True,player_keys_reserved_from_optional_time_cutoff=True,capacity_and_time_rejection=True,overflow_delta_rejected_without_unrecorded_bits=True,empty_and_failed_generation=True,all_object_keys=True,full_bitmap_plan_counts_work_blits_and_rejection_counters_match=True,guards_and_zero_register_preserved=True)
(b/'object-plan159-transactions.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
