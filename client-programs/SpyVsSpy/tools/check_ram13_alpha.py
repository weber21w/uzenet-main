#!/usr/bin/env python3
"""Check every old color pair and replacement color in native partial blending."""
import argparse
from hashlib import sha256
import json
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed,Rom,source_rom
from tile_encoding import pair_tables


def main(a):
    paths=('src/ram13_sprites.S','tests/ram13_alpha_fixture.S','tools/check_ram13_alpha.py',
           'src/ram13_config.h','src/sparse_config.h','tools/tile_encoding.py',
           'data/ram13/admit8.bin','data/ram13/reverse.bin','data/ram13/pairmask.bin',
           'data/ram13/chr-packed2.bin','data/ram13/packed.bin','data/mode13/encode.bin','data/ram13/hud-match.bin',
           'data/ram13/chr-bank1-low.bin','data/ram13/chr-bank1-high.bin','data/ram13/chr-bank1-rows.bin',
           'data/ram13/solid-prefix.inc',
           'data/ram13/native-pair-maps.bin')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,sy=build(a,'ram13-alpha',paths[:2])
    assert sy['spy_m13_encode']&255==0 and sy['spy_r13_packed']&255==0,'pixel lookup page alignment'
    encode,vertices=pair_tables();rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}');emu.wait()
            return emu.command('READ_REGS')
        stop('alpha_ready')
        for code in (1,2,3,4,8,12):
            for color in range(15):
                stop('alpha_ready')
                write_memory(emu,'SRAM',sy['alpha_color']&65535,bytes(((226 if code<4 else 241)+color,code)))
                before=emu.command('READ_REGS');after=stop('alpha_done')
                actual=emu.memory('SRAM',0x400,225)
                expected=bytes(encode[(color if code<4 else vertices[i]) |
                                      ((vertices[i+1] if code<4 else color)<<4)] for i in range(225))
                assert actual==expected,(code,color,[(i,x,y) for i,(x,y) in enumerate(zip(actual,expected)) if x!=y][:8])
                assert after['regs'][1]==0
                rows.append(dict(source_pair=code,color=color,old_pairs=225,clocks=after['cycle']-before['cycle']))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,rom_sha256=Rom.read(source_rom()).digest,
                fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),cases=90*225,results=rows)
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 20,250 native partial blends; all 15 colors, both pixel sides',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
