"""AVR oracle for renderer phase dispatch, budgets and workspace lifetimes."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');p.add_argument('--runner',type=Path);args=p.parse_args()
b=args.build_dir.resolve();b.mkdir(parents=True,exist_ok=True)
reports=[]
for online in (0,1):
    elf=b/f'object_control{online}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fshort-enums','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DFRAME_LINES=184','-DRAM_TILES_COUNT=54',f'-DWITH_UZENET={online}','-I'+str(ROOT),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_object_control_avr.c'),str(ROOT/'tools/native_object_control_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
    sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
    run=subprocess.run([str(args.runner or b/'video_check'),str(hexfile),str(sym['control_result']),'critical',str(dump)],capture_output=True,text=True)
    print(run.stdout,end='',flush=True)
    mem=dump.read_bytes()
    count=int.from_bytes(mem[sym['control_case']&4095:(sym['control_case']&4095)+4],'little')
    assert run.returncode==0,dict(online=online,error=mem[sym['control_error']&4095],case=count,stderr=run.stderr)
    assert count==145408,count
    reports.append(dict(online=online,cases=count,cycles=int(re.search(r'passed \((\d+) cycles',run.stdout)[1])))
report=dict(profiles=reports,total_cases=sum(r['cases'] for r in reports),all_mode_and_network_bytes=True,stream_phases_and_byte_accumulators=True,exact_room_boundary_and_counter_wrap=True,background_count_masking=True,preview_and_callback_arguments=True,transfer_decision_after_preview=True,rotation_published_after_replay=True,workspace_all_limit_bytes=True,workspace_alias_addresses_equal=True,workspace_alias_calls=True,workspace_pixels_and_guards_preserved=True,zero_register_preserved=True)
(b/'object-control82-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
