#!/usr/bin/env python3
"""Check native interval admission for all Y bytes and random crowded rows."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def main(a):
    paths=('src/frame_admission.S','src/mode13_config.h','tests/frame_admission_fixture.S',
           'tools/check_frame_admission.py','tools/check_fat.py','tools/emulator.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,sy=build(a,'frame-admission',(paths[0],paths[2]),('-DSPY_FRAME_HEIGHT=192',))
    rng=random.Random(0x916a);cases=[]
    for y in range(256):
        for control in (0,32):
            oam=bytearray([255,0,0,0]*64);oam[(y%64)*4]=y
            row=max(1,min(28,(y+1)//8))
            cases.append((f'y-{y}-height-{8 if not control else 16}',row,control,bytes(oam)))
    for i in range(128):
        oam=rng.randbytes(256)
        for control in (0,32):
            for row in (rng.randrange(1,29),1 if i%2 else 28):
                cases.append((f'crowd-{i}-{control}-{row}',row,control,oam))
    results=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait();return emu.command('READ_REGS')
        stop('admission_ready')
        for index,(name,row,control,oam) in enumerate(cases):
            if index:stop('admission_ready')
            write_memory(emu,'SRAM',0xd9c,oam)
            write_memory(emu,'SRAM',sy['admission_row']&65535,bytes((row,control)))
            stop('spy_frame_build_admission')
            before=emu.command('READ_REGS')
            preserve=(2,3,4,5,6,12,13,14,15,28,29)
            after=stop('admission_done')
            assert all(before['regs'][r]==after['regs'][r] for r in preserve),(name,'private ABI')
            assert after['regs'][1]==0
            expected=bytearray()
            for line in range(row*8,row*8+8):
                ids=[i for i in range(0,256,4) if oam[i]<line and line-oam[i]<(17 if control&32 else 9)][:8]
                expected+=bytes((len(ids),*ids))+bytes([255])*(8-len(ids))
            actual=emu.memory('SRAM',0xd9c+336,72)
            assert actual==expected,(name,actual.hex(),expected.hex())
            results.append(dict(name=name,cycles=after['cycle']-before['cycle']))
            if index%128==0 or index==len(cases)-1:print('PASS: interval admission',index+1,'/',len(cases),flush=True)
    for p,digest in hashes.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
    write_if_changed(elf.parent/'report.json',json.dumps(dict(passed=True,scope=__doc__,sources=hashes,cases=len(results),results=results,private_abi_checked=True,all_y_values_checked=True,heights=[8,16],emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest()),indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
