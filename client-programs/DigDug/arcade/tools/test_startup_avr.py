#!/usr/bin/env python3
"""Check the linked game's startup after poisoning every physical SRAM byte."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import tempfile
from cuzebox_session import launch

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--elf',type=Path,default=root/'arcade/game-default/DIGDUG-arcade-game.elf')
parser.add_argument('--baseline-elf',type=Path)
parser.add_argument('--emulator',type=Path,default=(root/'../../../cuzebox-ex/cuzebox').resolve())
parser.add_argument('--output',type=Path)
args=parser.parse_args()


def symbols(elf):
    return {name:int(address,16) for address,kind,name in
            (line.split() for line in subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines()
             if len(line.split())==3)}


def capture(elf):
    syms=symbols(elf)
    end=syms['__bss_end']
    assert syms['ram_tiles']==0x800100 and syms['palette']==0x800800
    assert syms['vram']==0x800900 and syms['spritesOn']==0x800d00
    with tempfile.TemporaryDirectory() as directory:
        rom=Path(directory)/'startup.hex'
        subprocess.run(['avr-objcopy','-O','ihex','-R','.eeprom',str(elf),str(rom)],check=True)
        captures=[]
        for poison in (0x5a,0xa5):
            with launch(args.emulator,rom,elf) as client:
                client.write_sram(0x100,bytes([poison])*4096)
                client.run_to('Initialize')
                actual=bytes(client.read_sram(0x100,end-0x800100))
                # All video RAM and ordinary BSS are cleared; spritesOn is
                # the only initialized byte (and must survive the new clear).
                expected=bytearray(len(actual));expected[0xc00]=1
                assert actual==expected,'Startup did not initialize SRAM correctly'
                captures.append(actual)
        return syms,captures


syms,captures=capture(args.elf)
assert syms['__uze_ram_start']==0x800100 and syms['__uze_ram_end']==0x800d00
assert syms['__data_start']==syms['__uze_ram_end']
if args.baseline_elf:
    old_syms,old_captures=capture(args.baseline_elf)
    assert old_captures==captures,'Startup SRAM differs from the baseline'
    # Every shared SRAM object keeps its address, including reserved aliases.
    ignored={'__data_start'}
    for name,address in old_syms.items():
        if 0x800100<=address<=old_syms['__bss_end'] and not name.startswith('__') and name not in ignored:
            assert syms.get(name)==address,(name,address,syms.get(name))
result=dict(elf_sha256=hashlib.sha256(args.elf.read_bytes()).hexdigest(),
            baseline_elf_sha256=hashlib.sha256(args.baseline_elf.read_bytes()).hexdigest() if args.baseline_elf else None,
            poison_patterns=[0x5a,0xa5],initialized_sram_bytes=len(captures[0]),
            video_ram_bytes=syms['__uze_ram_end']-syms['__uze_ram_start'],
            sram_image_sha256=hashlib.sha256(captures[0]).hexdigest(),
            scope='Linked game startup before Initialize; not full-game runtime validation')
print('AVR startup: PASS '+json.dumps(result))
if args.output:args.output.write_text(json.dumps(result,indent=2)+'\n')
