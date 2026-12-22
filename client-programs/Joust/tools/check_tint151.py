"""Actual AVR tinted/underlay cells, all alignments, aliasing and priority."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--clip',type=int,choices=[0,128],required=True);a=p.parse_args();b=a.out.resolve();b.mkdir(parents=True,exist_ok=True)
palette=(ROOT/'default/native/kernel/videoMode13/paletteTable.h').read_text().replace('__attribute__((section(".joust_palette_tables"),aligned(256),used,externally_visible))','PROGMEM __attribute__((aligned(256),used))')
(b/'tint_palette.inc').write_text(palette)
s=(ROOT/'tools/native_mode13_compositor.c').read_text();start=s.index('static void JoustTintCell(');end=s.index('\n#else',start)
ref=b/'tint_reference.c';ref.write_text('#include <stdint.h>\n#include <avr/pgmspace.h>\ntypedef uint8_t u8;typedef uint16_t u16;\nextern u8 ram_tiles[];\nextern const u8 PaletteExtendedToStandardTable[] PROGMEM,PaletteStandardToExtendedTable[] PROGMEM;\n'+s[start:end].replace('static void JoustTintCell','__attribute__((noinline)) void TintReference'))
source=[]
for row in range(32):
 for pair in range(4):
  source.append(0x22 if row<8 else 0xff if row<16 else ((row+pair)&15)|(((row*5+pair*3)&15)<<4) if row<24 else (0xff if pair<2 else ((row+pair*3)&15)|(((row*7+pair)&15)<<4)))
rows=[list(range(8)),list(range(8,16)),list(range(16,24)),list(range(31,23,-1))]
(b/'tint_source.inc').write_text('static const uint8_t TintBank[] PROGMEM={'+','.join(map(str,source))+'};\nstatic const uint8_t TintRows[4][8] PROGMEM={'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'};\n')
elf=b/'tint_cell_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
flags=['-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections',*['-I'+str(p) for p in (b,b/'kernel')]]
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_tint150_avr.c'),f'-DCLIP_MODE={a.clip}',str(ref),'-x','assembler-with-cpp',str(ROOT/'kernel/videoMode13/joustTintCell.s'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
assert all(sym[n]<65536 and sym[n]%256==0 for n in ('PaletteExtendedToStandardTable','PaletteStandardToExtendedTable'))
run=subprocess.run([str(ROOT/'default/native/video_check'),str(hexfile),str(sym['tint_result']),'critical',str(dump),str(sym['tint_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='')
if run.returncode:
 assert dump.exists(),dict(returncode=run.returncode,stdout=run.stdout,stderr=run.stderr)
 mem=dump.read_bytes();raise AssertionError(dict(error=mem[sym['tint_error']&4095],case=int.from_bytes(mem[sym['tint_case']&4095:(sym['tint_case']&4095)+2],'little'),stderr=run.stderr))
mem=dump.read_bytes()
word=lambda name:int.from_bytes(mem[sym[name]&4095:(sym[name]&4095)+2],'little')
assert word('tint_min_margin')>0
report=dict(budget_per_case_verified=True,minimum_cycle_margin=word('tint_min_margin'),measured_cell_max=word('tint_cell_max'),clip_mode=a.clip,cases=30720,mismatches=0,all_64_alignments=True,flips=2,game_colors=4,source_frames=4,slot_patterns=5,backdrops=3,aliased_destinations=True,transparent_and_missing_skips=True,underlay_priority=True,memory_guards_intact=True,zero_register_preserved=True,cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1]))
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
