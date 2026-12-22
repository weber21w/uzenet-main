"""Compare production skid/footstep AVR against retained C, including SFX order."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build-dir',type=Path,default=ROOT/'default/native');a=p.parse_args();b=a.build_dir.resolve()
b.mkdir(parents=True,exist_ok=True)
import shutil
shutil.copytree(ROOT/'default/native/kernel',b/'kernel',dirs_exist_ok=True)
runner=ROOT/'default/native/video_check'
ref=b/'ram_reference.c';ref.write_text((ROOT/'src/ram.c').read_text().replace('u8 ram[JOUST7800_RAM_SIZE];',''))
rows=[]
for first in range(0,59392,4096):
 count=min(4096,59392-first);elf=b/f'ground{first}.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 flags=['-mmcu=atmega644','-Os','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1','-ffunction-sections','-fdata-sections','-I'+str(ROOT/'include'),'-I'+str(b/'kernel'),f'-DGROUND_FIRST={first}',f'-DGROUND_COUNT={count}']
 subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_ground146_avr.c'),str(ref),str(ROOT/'tools/native_ground_avr.S'),str(ROOT/'tools/native_packed_code_avr.S'),str(ROOT/'tools/native_packed_ram_writer_avr.S'),str(b/'kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 run=subprocess.run([str(runner),str(hx),str(sym['ground_result']),'critical',str(dump)],capture_output=True,text=True)
 assert run.returncode==0,(first,run.stdout,run.stderr)
 mem=dump.read_bytes();at=lambda name:sym[name]&4095
 assert mem[at('ground_result')]==165 and int.from_bytes(mem[at('ground_case'):at('ground_case')+2],'little')==count
 assert mem[at('ram'):at('ram')+988]==mem[at('expected'):at('expected')+988]
 totals={kind:int.from_bytes(mem[at('ground_'+kind+'_cycles'):at('ground_'+kind+'_cycles')+4],'little') for kind in ('asm','c')}
 rows.append(dict(first=first,cases=count,cycles=totals));print(first,count,flush=True)
report=dict(cases=sum(row['cases'] for row in rows),ram_bytes_per_case=988,mismatches=0,sound_order_and_callback_state_compared=True,carry_compared=True,all_256_velocities=True,entry_indices=[0,1,2,3,4],transient_indices_through_6=True,timers=[0,1,2,255],all_10_slots=True,batches=rows)
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
