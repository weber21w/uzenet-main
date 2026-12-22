"""Exhaust every source/destination byte through production old/new BLEND macros."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];n=ROOT/'default/native';b=n/'blend152';b.mkdir(exist_ok=True)
palette=(n/'kernel/videoMode13/paletteTable.h').read_text().replace('__attribute__((section(".joust_palette_tables"),aligned(256),used,externally_visible))','PROGMEM __attribute__((aligned(256),used))')
(b/'blend_palette.inc').write_text(palette)
assembly=''
for name,path in [('BlendNew',ROOT/'kernel/videoMode13/joustNormalCell.s'),('BlendOld',n/'iteration281-build151/source/kernel/videoMode13/joustNormalCell.s')]:
 s=path.read_text();start=s.index('.macro BLEND');end=s.index('.endm',start)+len('.endm')
 assembly+=s[start:end]+f'\n.section .text.{name},"ax",@progbits\n.global {name}\n.type {name},@function\n{name}:\n mov r18,r24\n movw r26,r22\n BLEND\n ret\n.size {name},.-{name}\n.purgem BLEND\n'
(b/'blend_macros.S').write_text(assembly)
elf=b/'blend.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-I'+str(b),str(ROOT/'tests/native_blend152_avr.c'),str(b/'blend_macros.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
assert all(sym[k]%256==0 for k in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'))
run=subprocess.run([str(n/'video_check'),str(hexfile),str(sym['blend_result']),'critical',str(dump),str(sym['blend_marker']&4095)],text=True,capture_output=True)
print(run.stdout,end='');print(run.stderr,end='');run.check_returncode()
mem=dump.read_bytes();assert mem[sym['blend_error']&4095]==0
assert int.from_bytes(mem[sym['blend_case']&4095:(sym['blend_case']&4095)+4],'little')==65536
cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
assert cycles['cases']==65536 and cycles['asm']<cycles['c'] and cycles['asm_max']<cycles['c_max']
report=dict(cases=65536,all_source_bytes=True,all_destination_bytes=True,independent_palette_reference=True,transparent_destination_byte_preserved=True,mismatches=0,guards_intact=True,zero_register_preserved=True,cycles=cycles)
(b/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
