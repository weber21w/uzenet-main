#!/usr/bin/env python3
"""Check RAM allocation and single-use retired tiles against a set model."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def main(a):
    paths=('src/frame_tile_pool.S','src/mode13_config.h','tests/frame_pool_fixture.S',
           'tools/check_frame_pool.py','tools/check_fat.py','tools/emulator.py')
    inputs={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,sy=build(a,'frame-pool',(paths[0],paths[2]),('-DSPY_FRAME_HEIGHT=192',))
    rng=random.Random(0x6404);cases=[]
    for prefix in (0,1,14,32,63,64):
        available=list(range(prefix,64))
        for count in (0,len(available)//2,len(available)):
            live=set(rng.sample(available,count));retire=sorted(live)[::2]+([0] if prefix else [])+[64,255]
            cases.append((prefix,live,retire))
    for _ in range(46):
        prefix=rng.randrange(33);live=set(rng.sample(range(prefix,64),rng.randrange(65-prefix)))
        retire=sorted(live)[::2]+([prefix-1] if prefix else [])+[64,255]
        cases.append((prefix,live,retire))
    cases.append((0,set(range(40)),list(range(22))))
    rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait()
        stop('pool_ready')
        for index,(prefix,live,retire) in enumerate(cases):
            if index:stop('pool_ready')
            view=bytearray([255])*(33*24)
            for position,tile in enumerate(sorted(live)):view[position]=tile
            write_memory(emu,'SRAM',0xa00,view)
            write_memory(emu,'SRAM',0xd9c,bytes([255])*128+bytes(retire))
            write_memory(emu,'SRAM',sy['spy_m13_bg_count']&65535,bytes((prefix,len(retire))))
            stop('pool_done')
            counts=emu.memory('SRAM',sy['pool_free_count']&65535,3)
            assert counts[2]==0,('native allocation status',index,counts)
            free=bytes(sorted(set(range(prefix,64))-live))
            reused=bytes(sorted(set(retire)&live-set(range(prefix))))
            assert counts[:2]==bytes((len(free),len(reused))),('counts',index,counts,free,reused)
            assert emu.memory('SRAM',0xd9c,len(free))==free,('free IDs',index)
            assert emu.memory('SRAM',0xd9c+64,len(reused))==reused,('retired IDs',index)
            assert not set(free)&live and set(reused)<=live
            rows.append(dict(prefix=prefix,old_live=sorted(live),allocated=list(free),retired=list(reused)))
    for p,digest in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
    write_if_changed(elf.parent/'report.json',json.dumps(dict(passed=True,scope=__doc__,sources=inputs,
        cases=len(rows),results=rows,displayed_tiles_never_allocated_as_free=True,
        retired_ids_returned_once=True,background_prefix_protected=True),indent=2)+'\n')
    print('PASS: RAM tile allocator',len(rows),'cases',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
