"""Actual AVR normal cells against an independent per-pixel reference."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];native=ROOT/'default/native'
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--source',type=Path,default=ROOT/'kernel/videoMode13/joustNormalCell.s');a=p.parse_args();b=a.out.resolve();b.mkdir(parents=True,exist_ok=True)
palette=(native/'kernel/videoMode13/paletteTable.h').read_text().replace('__attribute__((section(".joust_palette_tables"),aligned(256),used,externally_visible))','PROGMEM __attribute__((aligned(256),used))')
(b/'normal_palette.inc').write_text(palette)
def arr(name,values):
 return 'static const uint8_t '+name+'[] PROGMEM={'+','.join(map(str,values))+'};\n'
s='';banks=[];maps=[];masks=[];extents=[]
for bank in range(4):
 source=[]
 for row in range(256):
  for pair in range(4):
   kind=(row//8)%8
   source.append(0xff if kind==0 else 0x22 if kind==1 else
       ((row+pair+bank)&15)|(((row*5+pair*3+bank*7)&15)<<4) if kind==2 else
       (0x3f if pair==3 else 0xff) if kind==3 else
       (0xf4 if pair==0 else 0xff) if kind==4 else
       (0xff if row&1 else 0x71) if kind==5 else
       (0xff if pair==1 else 0xa8) if kind==6 else 0xf0)
 rowmap=[((tile*8+y)*(1+bank*2)+bank*31)&255 for tile in range(64) for y in range(8)]
 coverage=[]
 for row in range(256):
  coverage.append(sum(1<<x for x in range(8) if (source[row*4+x//2]>>(4*(x&1)))&15!=15))
 bounds=[]
 for tile in range(64):
  visible=[y for y in range(8) if coverage[rowmap[tile*8+y]]]
  bounds.append(visible[0]|(visible[-1]<<3) if visible else 128)
 s+=arr(f'NormalBank{bank}',source)+arr(f'NormalRows{bank}',rowmap)+arr(f'NormalMasks{bank}',coverage)+arr(f'NormalBounds{bank}',bounds)
s+='const uint16_t sprites_tile_banks[4]={' + ','.join(f'(uint16_t)NormalBank{i}' for i in range(4))+'};\n'
for name,prefix in [('JoustNativeRowMaps','NormalRows'),('JoustNativeCoverage','NormalMasks'),('JoustNativeVerticalBounds','NormalBounds')]:
 s+='const uint8_t *const '+name+'[4] PROGMEM={'+','.join(prefix+str(i) for i in range(4))+'};\n'
(b/'normal_source.inc').write_text(s)
elf=b/'normal_cell_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-I'+str(b),str(ROOT/'tests/native_normal_cell_avr.c'),'-x','assembler-with-cpp',str(a.source.resolve()),str(ROOT/'tools/native_partition_coverage_avr.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
assert all(sym[n]<65536 and sym[n]%256==0 for n in ('PaletteExtendedToStandardTable','PaletteStandardToExtendedTable'))
run=subprocess.run([str(native/'video_check'),str(hexfile),str(sym['normal_result']),'critical',str(dump),str(sym['normal_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stdout=run.stdout,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['normal_error']&4095],case=int.from_bytes(mem[sym['normal_case']&4095:(sym['normal_case']&4095)+2],'little'),stderr=run.stderr))
report=dict(cases=40960,mismatches=0,all_64_alignments=True,flips=2,source_banks=4,source_frames=8,slot_patterns=5,backdrops=2,aliased_destinations=True,transparent_and_missing_skips=True,memory_guards_intact=True,zero_register_preserved=True,reference='unchanged independent per-pixel C; baseline uses identical fixture',cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
