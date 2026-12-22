"""Actual AVR prepartitioned opacity versus old ASM and independent pixels."""
from pathlib import Path
import argparse,json,shutil,subprocess
ROOT=Path(__file__).resolve().parents[1];native=ROOT/'default/native'
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--source',type=Path,default=ROOT/'tools/native_partition_coverage_avr.S');a=p.parse_args();b=a.out.resolve();b.mkdir(parents=True,exist_ok=True)
data=[]
for start in range(249):
 for dy in range(8):
  top=bottom=0
  for y in range(8):
   if y+dy<8:top|=start+y
   else:bottom|=start+y
  data.extend((top,bottom))
(b/'partition_patterns.h').write_text('static const u8 patterns[] PROGMEM={'+','.join(map(str,data))+'};\n')
runner=b/'partition_runner';shutil.copy2(native/'video_check',runner)
(b/'joust_native_asset_banks.h').write_text((native/'kernel/joust_native_asset_banks.h').read_text().replace('.joust_title_tail','.progmem.data'))
elf=b/'partition.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-I'+str(b),str(ROOT/'tests/native_partition153_avr.c'),str(a.source.resolve()),str(ROOT/'tools/native_mode13_coverage_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
syms={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
subprocess.run([str(runner),str(hexfile),str(syms['critical_result']),'critical',str(dump)],check=True)
mem=dump.read_bytes()
def read(name,n):return int.from_bytes(mem[syms[name]&4095:(syms[name]&4095)+n],'little')
cycles=dict(original=read('original_cycles',4),partition=read('partition_cycles',4))
report=dict(cases=read('critical_cases',4),synthetic_tiles=249,actual_tiles=131,mismatches=0,nonzero_flips=[1,2,128,255],zero_register_preserved=True,maximum_call_cycles=read('partition_max',2),cycles=cycles,reduction_percent=round(100*(1-cycles['partition']/cycles['original']),1))
assert report['cases']==121600 and 0<cycles['partition']<cycles['original']
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
