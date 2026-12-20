#!/usr/bin/env python3
"""Verify bounded native SPI receives, continuation, boundaries and timing.

Standalone receive latency is measured without raster overlap. Caller owns the
bus, including the one-byte pending pipeline; no final field deadline claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def main(args):
    kernel=Path(args.kernel).resolve()/'spiram.s';sources=('src/sparse_prefetch.S','tests/sparse_prefetch_fixture.S')
    directory=ROOT/'data/tests/sparse-receiver';elf,symbols=build(args,'sparse-receiver',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in (*sources,'tools/check_sparse_receiver.py')}
    data=bytes((i*73+(i>>3)*17+(i>>9)*59+0x51)&255 for i in range(0x20000));results=[];abi=set();cursor=0;replays=0
    a=lambda n:symbols[n]&4095
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('receiver_ready');write_memory(emu,'SPIRAM',0,data)
        guards=[]
        for start,size in ((0x100,2048),(a('receiver_lut'),1025),(a('receiver_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            value=bytes((i*31+19)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,value);guards.append((start,value))
        seed=bytes((i*53+29)&255 for i in range(100))
        def invoke(kind,address,count):
            nonlocal cursor
            stop('receiver_run');write_memory(emu,'SRAM',a('receiver_kind'),bytes([kind,address>>16])+struct.pack('<H',address&65535)+bytes([count]))
            write_memory(emu,'SRAM',a('receiver_buffer'),seed)
            if kind==0:cursor=address
            if 'spy_sparse_prefetch_begin' not in abi:
                stop('spy_sparse_prefetch_begin');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('Begin ABI',r)
                abi.add('spy_sparse_prefetch_begin')
            stop('spy_sparse_prefetch_read');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('Read ABI',r)
            assert after['regs'][1]==0;abi.add('spy_sparse_prefetch_read');clocks=after['cycle']-before['cycle']
            stop('receiver_done');out=emu.memory('SRAM',a('receiver_buffer'),100);status=emu.memory('SRAM',a('receiver_status'),1)[0]
            if 1<=count<=100:
                expected=bytes(data[(cursor+i)&0x1ffff] for i in range(count))+seed[count:]
                assert status==0 and out==expected,(kind,address,count,cursor,out.hex(),expected.hex())
                assert clocks==18*count+8,(count,'Receive clocks',clocks)
                cursor=(cursor+count)&0x1ffff
            else:assert status==1 and out==seed,(count,'Invalid receive changed destination')
            results.append(dict(kind=kind,address=address,count=count,status=status,function_cycles=clocks,output_sha256=sha256(out).hexdigest()))
        for address in (0,0xff,0xfff8,0x10000,0x1fff8):
            for count in range(1,101):invoke(0,address,count)
            for count in (0,101,255):
                invoke(0,address,count);invoke(1,address,7)
        # Replay each complete chain from an explicit restart; individual read
        # calls retain the hardware stream rather than reopening per block.
        for address in (0x7ff0,0xfff0,0x1fff0):
            for replay in range(2):
                start=len(results)
                for count in range(1,101):invoke(0 if count==1 else 1,address,count)
                chain=results[start:]
                if replay:assert [r['output_sha256'] for r in chain]==previous;replays+=1
                else:previous=[r['output_sha256'] for r in chain]
        for start,value in guards:assert emu.memory('SRAM',start,len(value))==value,('SRAM guard',hex(start))
        assert emu.memory('SPIRAM',0,len(data))==data
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,calls=len(results),continuous_chain_replays=replays,sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),kernel_spiram_sha256=sha256(kernel.read_bytes()).hexdigest(),
        source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,saved_register_apis=sorted(abi),
        receive_spacing_clocks=18,valid_call_cycles='18*count+8',maximum_receive_bytes=100,
        external_memory_unchanged=True,raster_overlap_qualified=False,results=results)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: native sparse receive {len(results)} calls; bank/chip wrap, continuous chains and exact 18-clock spacing')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
