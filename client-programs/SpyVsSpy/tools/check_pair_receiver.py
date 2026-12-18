#!/usr/bin/env python3
"""Check native SPI-to-pair expansion, carry-dependent parsing and continuation.

All 32-bit masks are accepted by this bounded decoder; native field production
separately limits composite cells to sixteen. No active raster overlap claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
from check_fat import build, write_memory
from emulator import Emulator
from rom import ROOT, write_if_changed
from sparse_format import unpack, pair_tables


def pairs(raw):
    pixels=unpack(raw);table,_=pair_tables()
    return bytes(table[a|b<<4] for a,b in zip(pixels[::2],pixels[1::2]))


def rows():
    masks=[1<<i for i in range(32)]
    masks += [(1<<n)-1 for n in range(33)]
    masks += [((1<<n)-1)<<(32-n) for n in range(33)]
    masks += [0x55555555,0xaaaaaaaa,0x80000001]
    rng=random.Random(0x50414952)
    masks += [rng.getrandbits(32) for _ in range(64)]
    for number,mask in enumerate(dict.fromkeys(masks)):
        body=bytes((number*19+i*73+(i>>3)*17)&255 for i in range(64+2*mask.bit_count()))
        yield mask.to_bytes(4,'little')+body
    for start in range(0,256,64):
        yield (0xffff).to_bytes(4,'little')+bytes(range(start,start+64))+bytes(range(32))
        yield bytes(4)+bytes(range(start,start+64))


def main(args):
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_pairs.S','src/sparse_prefetch.S','tests/pair_receiver_fixture.S')
    elf,symbols=build(args,'pair-receiver',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    directory=elf.parent;inputs=list(rows());a=lambda n:symbols[n]&65535
    paths=(*sources,'tools/check_pair_receiver.py','tools/sparse_format.py','tools/emulator.py','tools/check_fat.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths};results=[];replays=0
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('pair_receiver_ready');guards=[]
        for start,size in ((0x100,2048),(a('pair_fixture_lut'),1025),(a('pair_fixture_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            value=bytes((i*31+7)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,value);guards.append((start,value))
        for address in (0x7ff0,0xfff8,0x1fff8):
            external=bytearray((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000));stream=b''.join(inputs)
            for i,v in enumerate(stream):external[(address+i)&0x1ffff]=v
            write_memory(emu,'SPIRAM',0,external)
            for replay in range(2):
                chain=[]
                for number,raw in enumerate(inputs):
                    stop('pair_receiver_run')
                    write_memory(emu,'SRAM',a('pair_fixture_kind'),bytes([int(number!=0),address>>16])+struct.pack('<H',address&65535))
                    write_memory(emu,'SRAM',a('pair_fixture_buffer'),bytes([0xa7])*128)
                    stop('spy_sparse_pairs_read')
                    emu.commands([f'WRITE_REG R{r} {(r*53+number*17)&255}' for r in (*range(2,18),26,27,28,29)])
                    before=emu.command('READ_REGS');emu.command('MEM_TRACE CLEAR');emu.command('MEM_TRACE ENABLE')
                    emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    emu.command('MEM_TRACE DISABLE');trace=emu.command('MEM_TRACE STATUS')
                    assert trace['first_seq']==0 and trace['count']<trace['capacity'],'Trace overflow'
                    events=[];seq=0
                    # The API caps each page and may shorten it for JSON
                    # output size. Consume next_seq instead of assuming the
                    # requested count was returned.
                    while len(events)<trace['count']:
                        page=emu.command(f'MEM_TRACE READ {seq} 256');assert page['events']
                        events.extend(page['events']);seq=page['next_seq']
                    assert len(events)==trace['count']
                    reads=[e['abs_cycle']-before['cycle'] for e in events if e['region']=='IO' and e['mode']=='R' and e['addr']==0x4e]
                    assert reads==list(range(18,18*len(raw)+1,18)),(number,'SPI spacing',reads)
                    elapsed=after['cycle']-before['cycle'];assert elapsed==18*len(raw)+31,(number,elapsed,len(raw))
                    for r in (*range(1,18),26,27,28,29):assert before['regs'][r]==after['regs'][r],('ABI',r)
                    stop('pair_receiver_done');actual=emu.memory('SRAM',a('pair_fixture_buffer'),128)
                    assert emu.memory('SRAM',a('pair_fixture_status'),2)==bytes([0,len(raw)])
                    assert actual==pairs(raw),(number,'Expanded pairs')
                    chain.append(sha256(actual).hexdigest())
                    results.append(dict(address=address,replay=replay,case=number,raw_bytes=len(raw),function_cycles=elapsed,pairs_sha256=chain[-1]))
                if replay:assert chain==previous;replays+=1
                previous=chain
            assert emu.memory('SPIRAM',0,len(external))==external
        for start,value in guards:assert emu.memory('SRAM',start,len(value))==value,('Guard',hex(start))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=sha256(kernel.read_bytes()).hexdigest(),
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        cases=len(inputs),calls=len(results),chain_replays=replays,bytes_per_output_row=128,spi_spacing_clocks=18,
        call_cycles='18*raw_bytes+31',source_bytes_preserved=2048,lut_bytes_preserved=1025,
        external_memory_unchanged=True,active_raster_overlap_qualified=False,results=results)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: native pair receiver {len(results)} calls, {len(inputs)} masks/data cases, 18-clock transfers and three chain replays')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
