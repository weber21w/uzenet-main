"""Real dictionary lookup and clipping against independent source-row coverage."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native'
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--baseline',action='store_true');a=p.parse_args();b=a.out.resolve();b.mkdir(parents=True,exist_ok=True)
header=(n/'kernel/joust_native_asset_banks.h').read_text().replace('.joust_title_tail','.progmem.data')
(b/'joust_native_asset_banks.h').write_text(header)
source=n/'iteration283-build153/source' if a.baseline else ROOT
elf=b/'coverage.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DVIDEO_MODE=13','-DSCREEN_TILES_V=23','-DRAM_TILES_COUNT=62','-DMAX_SPRITES=38','-DEXTENDED_PALETTE=1']
flags+=['-I'+str(p) for p in (ROOT/'include',b,n/'kernel',ROOT/'kernel')]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_coverage154_avr.c'),str(source/'tools/native_sprite_coverage_avr.S'),str(source/'tools/native_partition_coverage_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
run=subprocess.run([str(n/'video_check'),str(hexfile),str(sym['coverage_result']),'critical',str(dump),str(sym['coverage_marker']&4095)],capture_output=True,text=True)
print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()
mem=dump.read_bytes();assert mem[sym['coverage_error']&4095]==0
assert int.from_bytes(mem[sym['coverage_case']&4095:(sym['coverage_case']&4095)+4],'little')==107456
cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
assert cycles['cases']==107456
report=dict(cases=107456,coordinate_pairs=65536,all_131_production_tiles=True,all_64_alignments=True,flips=[0,1,2,128,255],hud_and_screen_edge_clipping=True,mismatches=0,zero_register_preserved=True,unchanged_independent_source_row_reference=True,cycles=cycles)
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
