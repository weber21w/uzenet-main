#!/usr/bin/env python3
"""Compare every three-color native palette setup through the resident converter."""
import argparse
from hashlib import sha256
from itertools import product
import json
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed
from tile_encoding import pair_tables


def main(a):
    paths=('src/ram13_sprites.S','tests/ram13_pairs_fixture.S','tools/check_ram13_pairs.py',
           'src/ram13_config.h','src/sparse_config.h','tools/tile_encoding.py',
           'data/ram13/admit8.bin','data/ram13/reverse.bin','data/ram13/pairmask.bin',
           'data/ram13/chr-packed2.bin','data/ram13/packed.bin','data/mode13/encode.bin',
           'data/ram13/hud-match.bin','data/ram13/native-pair-maps.bin',
           'tools/generate_ram13.py','data/ram13/chr-native4.bin','data/source/chr.bin')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    native4=(ROOT/'data/ram13/chr-native4.bin').read_bytes()
    original=(ROOT/'data/source/chr.bin').read_bytes()
    assert len(native4)==16384
    for tile in range(512):
        for y in range(8):
            for x in range(8):
                pixel=(native4[tile*32+y*4+x//2]>>(4*(x&1)))&15
                source=((original[tile*16+y]>>(7-x))&1)|(((original[tile*16+y+8]>>(7-x))&1)<<1)
                assert pixel==(source or 15),(tile,x,y,'native4 pixel')
    elf,sy=build(a,'ram13-pairs',paths[:2],('-I../src',))
    encode,_=pair_tables();common={(2,0,5),(0,0,5)}
    cases=[(key,behind*32,number%4) for number,key in enumerate(product(range(15),repeat=3)) for behind in (0,1)]
    cases += [(key,behind*32|flip,palette) for key in sorted(common)
              for behind,palette,flip in product((0,1),range(4),(0,64,128,192))]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}');emu.wait()
            return emu.command('READ_REGS')
        stop('pairs_ready');emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        for start in range(0,len(cases),16):
            if start:stop('pairs_ready')
            batch=cases[start:start+16];packet=bytearray();expected=bytearray()
            for offset,(key,flags,palette) in enumerate(batch):
                colors=bytearray((j*7+start+offset)%15 for j in range(16))
                colors[palette*4+1:palette*4+4]=bytes(key)
                packet.extend(colors+bytes([flags|palette]));mapping=(0,*key)
                for code in range(16):
                    left,right=code&3,code>>2;pair=mapping[left]|mapping[right]<<4
                    if flags&32 or not code:value=pair
                    elif left and right:value=encode[pair]
                    elif left:value=226+mapping[left]
                    else:value=241+mapping[right]
                    expected.append(value)
            write_memory(emu,'SRAM',0x200,packet)
            write_memory(emu,'SRAM',sy['pairs_count']&65535,bytes([len(batch)]))
            out=stop('pairs_done');actual=emu.memory('SRAM',0x400,len(expected))
            assert actual==expected,(start,[(i,x,y) for i,(x,y) in enumerate(zip(actual,expected)) if x!=y][:8])
            assert out['regs'][1]==0 and out['regs'][8]==batch[-1][1]|batch[-1][2]
            if start%1024==0 or start+len(batch)==len(cases):print(f'PASS: native palette tables {start+len(batch)}/{len(cases)}',flush=True)
        emu.command('PROFILE OFF')
        assert 'spy_r13_native_pairs_copy' not in sy,'obsolete resident codebook path'
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,cases=len(cases),pair_bytes_compared=len(cases)*16,
                original_chr_pixels_checked=32768,native4_intermediate_bytes=len(native4),
                resident_prebuilt_codebooks=False,all_runtime_identity_triples=True,
                fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest())
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(cases)} palette/priority tables through resident conversion',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
