"""Exercise native dispatcher order, frame initialization and ABI on AVR."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build-dir',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);a=p.parse_args()
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
elf=b/'view_scene_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-inline','-fshort-enums','-DJOUST_NATIVE_VIDEO=1','-I'+str(ROOT/'include'),str(ROOT/'tests/native_view_scene_avr.c'),str(ROOT/'tools/native_view_scene_avr.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(a.runner),str(hexfile),str(sym['scene_result']),'critical',str(dump),str(sym['scene_marker'])],capture_output=True,text=True)
print(run.stdout,end='',flush=True)
assert run.returncode==0,(run.stderr,dump.read_bytes()[sym['scene_error']&4095])
timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',run.stdout)[1]);assert timing['cases']==2048,timing
report=dict(cases=2048,all_rotations=True,null_sink_and_context=True,callback_mutation=True,caller_clobbers=True,zero_register=True,exact_frame_and_order=True,timing=timing)
(b/'view-scene86-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
