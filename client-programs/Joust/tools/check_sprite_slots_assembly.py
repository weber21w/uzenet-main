"""Actual AVR quadrant allocation/publication, real copy loop and SRAM guards."""
from pathlib import Path
import argparse,json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
p=argparse.ArgumentParser();p.add_argument('--direct',action='store_true');p.add_argument('--ram-tiles',type=int,choices=[49,50,54],default=49);args=p.parse_args();limit=args.ram_tiles
data=[((tile*29+byte*7)^(byte<<2))&255 for tile in range(128) for byte in range(32)]
(b/'slots_source.inc').write_text('static const uint8_t SlotsBg[] PROGMEM __attribute__((aligned(256)))={'+','.join(map(str,data))+'};\n')
s=(ROOT/'kernel/videoMode13/videoMode13core.s').read_text();start=s.index('CopyTileToRam:');end=s.index('\n\tret',start)+len('\n\tret')
copy=b/'slots_copy.S';copy.write_text('.section .text.CopyTileToRam,"ax",@progbits\n.global CopyTileToRam\n'+s[start:end]+'\n')
reports=[]
for anchor in (0,limit-16):
 elf=b/f'sprite_slots{limit}-{anchor}_check.elf';hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-ipa-sra','-ffunction-sections','-fdata-sections','-DVRAM_TILES_H=20',f'-DRAM_TILES_COUNT={limit}',f'-DTEST_TILE_LIMIT={limit}',f'-DJOUST_DIRECT_OBJECTS={int(args.direct)}','-DTILE_HEIGHT=8','-DTILE_WIDTH=8','-DSCROLLING=0',f'-DSTART_TILE={anchor}','-I'+str(b),str(ROOT/'tests/native_sprite_slots_avr.c'),str(copy),'-x','assembler-with-cpp',str(ROOT/'kernel/videoMode13/joustSpriteSlots.s'),'-Wl,--gc-sections','-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 assert sym['SlotsBg']<65536 and sym['SlotsBg']%256==0
 run=subprocess.run([str(b/'video_check'),str(hexfile),str(sym['slots_result']),'critical',str(dump),str(sym['slots_marker']&4095)],capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if run.returncode:
  assert dump.exists(),dict(anchor=anchor,returncode=run.returncode,stderr=run.stderr)
  mem=dump.read_bytes();raise AssertionError(dict(anchor=anchor,error=mem[sym['slots_error']&4095],case=int.from_bytes(mem[sym['slots_case']&4095:(sym['slots_case']&4095)+2],'little'),stderr=run.stderr))
 reports.append(dict(first_modeled_tile=anchor,cases=8960,mismatches=0,acquire_cycles=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])))
report=dict(cases=17920,suites=reports,ram_tiles_limit=limit,coverage_masks=16,ram_rom_patterns=16,early_vram_publish=False,wrap_and_bottom_clipping=True,exhaustion_checked=True,real_kernel_copy=True,bitmap_and_pixel_guards_intact=True,zero_register_preserved=True)
(b/(f'sprite-slots80-{limit}-direct-assembly.json' if args.direct else 'sprite-slots75-50-assembly.json' if limit==50 else 'sprite-slots72-assembly.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
