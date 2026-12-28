#!/usr/bin/env python3
"""Execute fresh-tile AVR code against the ordinary pixel compositor."""
from pathlib import Path
import argparse
import tempfile
import random
import subprocess
import sys
from avr_cycle_sim import Cpu, Program
from blitter_runner import SYMBOLS, code_to_standard_table
from validate_mode13_blitter import reference, STD_TO_EXT, EXT_TO_STD
from blit_codec import encode

root=Path(__file__).resolve().parents[1]
subprocess.run([sys.executable,str(root/'tools/build_fresh_blitter.py')],check=True)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--single-scratch',action='store_true',help='exercise the private static-bank, one-descriptor path')
args=parser.parse_args()
symbols=dict(SYMBOLS, tile_table_hi=0x40,sprite_tiles=0x4000,bonus_sprite_tiles=0x4200)
flags=['-DDD_GAME_STATIC_BANKS','-DMAX_SPRITES=1'] if args.single_scratch else []
with tempfile.TemporaryDirectory() as temp:
    assembly=Path(temp)/'fresh.s'
    assembly.write_text(subprocess.check_output(['cpp','-P',*flags,str(root/'kernel_local/blitter_fresh.s')],text=True))
    program=Program(assembly,symbols)
rng=random.Random(49)
cycles=[]
for n in range(128):
    source=bytes(rng.randrange(256) for _ in range(32))
    background=bytearray(rng.randrange(225) for _ in range(32))
    for flip in range(4):
        cpu=Cpu(program)
        page=0x25+(n%3)*2
        bg_tile=n%128
        cpu.sram[0x40]=page
        bg_address=page*256+bg_tile*32
        cpu.flash[bg_address:bg_address+32]=background
        bank=n%(2 if args.single_scratch else 4)
        base=0x4000+bank*0x200
        cpu.sram[SYMBOLS['sprites_tile_banks']+bank*2]=base&255
        cpu.sram[SYMBOLS['sprites_tile_banks']+bank*2+1]=base>>8
        sprite=0 if args.single_scratch else n%32
        source_tile=n%8
        cpu.sram[SYMBOLS['sprites']+sprite*4+2]=source_tile
        cpu.sram[SYMBOLS['sprites']+sprite*4+3]=flip|(bank<<6)|((n&15)<<2)
        src_address=base+source_tile*32
        cpu.flash[src_address:src_address+32]=bytes(encode(source))
        codes=code_to_standard_table(EXT_TO_STD)
        for i in range(256):
            cpu.flash[SYMBOLS['PaletteExtendedToStandardTable']+i]=EXT_TO_STD.get(i,0)
            cpu.flash[SYMBOLS['PaletteStandardToExtendedTable']+i]=STD_TO_EXT.get(i,0)
            pair=codes[i]
            swap=(pair>>4)|((pair&15)<<4)
            cpu.flash[SYMBOLS['BlitCodeFlipTable']+i]=encode([swap])[0]
        dest_tile=n%4
        dest=SYMBOLS['ram_tiles']+dest_tile*32
        cpu.sram[dest-1:dest+33]=bytes([165])*34
        cpu.r[24]=sprite; cpu.r[22]=dest_tile; cpu.r[20]=bg_tile
        for reg in (*range(2,18),28,29): cpu.r[reg]=100+reg
        cycles.append(cpu.run('BlitFreshAligned'))
        expected=reference(source,background,0,0,0,0,bool(flip&1),bool(flip&2))
        assert cpu.sram[dest:dest+32]==expected,(n,flip)
        assert cpu.sram[dest-1]==165 and cpu.sram[dest+32]==165
        assert cpu.r[1]==0
        assert all(cpu.r[reg]==100+reg for reg in (*range(2,18),28,29))
print(f'Fresh aligned AVR: PASS (512 cases, {2 if args.single_scratch else 4} banks/flips, bounds/ABI); cycles {min(cycles)}..{max(cycles)}')
