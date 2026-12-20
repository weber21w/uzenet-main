#!/usr/bin/env python3
"""Verify self-delimiting raw SPI packets and all native field packet streams.

This is a blocking receive baseline. It does not qualify pixel/audio overlap.
Malformed masks stop after their four-byte header; restart is required.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from check_pair_receiver import rows
from emulator import Emulator
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def inputs():
    valid=[raw for raw in rows() if int.from_bytes(raw[:4],'little').bit_count()<=16]
    # Every possible value in every header byte, with exactly sixteen bits.
    for value in range(256):
        other=value*73&255;mask=bytes([value,other,value^255,other^255])
        valid.append(mask+bytes((i*73+value*17)&255 for i in range(96)))
    invalid=[]
    for count in range(17,33):
        for top in (False,True):
            mask=((1<<count)-1)<<(32-count if top else 0)
            invalid.append(mask.to_bytes(4,'little')+bytes((i*37+count)&255 for i in range(64+2*count)))
    return valid,invalid


def main(args):
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_packet.S','src/sparse_prefetch.S','tests/pair_receiver_fixture.S')
    elf,symbols=build(args,'packet-receiver',(*sources,str(kernel)),('-Wl,-Tdata=0x800900','-Dspy_sparse_pairs_read=spy_sparse_packet_read'))
    directory=elf.parent;a=lambda n:symbols[n]&65535;valid,invalid=inputs()
    archives=sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=(*sources,'tools/check_packet_receiver.py','tools/check_pair_receiver.py','tools/emulator.py','tools/check_fat.py',
           *(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};kernel_hash=h(kernel);results=[];native=[]
    if args.quick:valid=valid[:4];invalid=invalid[:2]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'run') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
        stop('pair_receiver_ready');guards=[]
        for start,size in ((0x100,2048),(a('pair_fixture_lut'),1025),(a('pair_fixture_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            value=bytes((i*31+7)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,value);guards.append((start,value))
        external=bytearray((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000));write_memory(emu,'SPIRAM',0,external)
        def receive(raw,address,continuation,trace=False,number=0):
            stop('pair_receiver_run')
            write_memory(emu,'SRAM',a('pair_fixture_kind'),bytes([int(continuation),address>>16])+struct.pack('<H',address&65535))
            write_memory(emu,'SRAM',a('pair_fixture_buffer'),bytes([0xa7])*128)
            count=int.from_bytes(raw[:4],'little').bit_count();accepted=count<=16
            if trace:
                stop('spy_sparse_packet_read')
                emu.commands(f'WRITE_REG R{r} {(r*53+number*17)&255}' for r in (*range(2,18),28,29))
                before=emu.command('READ_REGS');emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');emu.command('MEM_TRACE DISABLE')
                info=emu.command('MEM_TRACE STATUS');assert info['first_seq']==0 and info['count']<info['capacity']
                events=[];seq=0
                while len(events)<info['count']:
                    page=emu.command(f'MEM_TRACE READ {seq} 128');assert page['events'];events+=page['events'];seq=page['next_seq']
                reads=[e['abs_cycle']-before['cycle'] for e in events if e['region']=='IO' and e['mode']=='R' and e['addr']==0x4e]
                expected=[17,37,57,77]+(list(range(104,104+18*(len(raw)-4),18)) if accepted else [])
                assert reads==expected,('Packet SPI timing',number,reads,expected)
                clocks=after['cycle']-before['cycle'];assert clocks==(18*len(raw)+26 if accepted else 106),(number,clocks)
                for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],('Packet ABI',r,number)
            stop('pair_receiver_done')
            copied=raw if accepted else raw[:4]
            assert emu.memory('SRAM',a('pair_fixture_status'),2)==bytes([not accepted,len(raw) if accepted else 0])
            assert emu.memory('SRAM',a('pair_fixture_buffer'),128)==copied+bytes([0xa7])*(128-len(copied)),('Raw bytes/guard',number)
            return clocks if trace else None
        for address in ((0x7ff0,) if args.quick else (0x7ff0,0xfff8,0x1fff8)):
            stream=b''.join(valid)
            for i,value in enumerate(stream):external[(address+i)&0x1ffff]=value
            write_memory(emu,'SPIRAM',0,external)
            for replay in range(2):
                for number,raw in enumerate(valid):
                    clocks=receive(raw,address,number!=0,True,number)
                    results.append(dict(address=address,replay=replay,case=number,raw_bytes=len(raw),cycles=clocks))
            assert emu.memory('SPIRAM',0,len(external))==external
            print(f'PASS: self-delimiting packets across bank/chip address {address:05x}',flush=True)
        for number,raw in enumerate(invalid):
            address=0x1fff8
            for i,value in enumerate(raw):external[(address+i)&0x1ffff]=value
            write_memory(emu,'SPIRAM',0,external);clocks=receive(raw,address,False,True,number)
            results.append(dict(invalid=True,foreground_cells=int.from_bytes(raw[:4],'little').bit_count(),cycles=clocks))
        assert emu.memory('SPIRAM',0,len(external))==external
        if not args.quick:
            for index,path in enumerate(archives):
                raw=path.read_bytes();offsets=struct.unpack_from('<241H',raw,64)
                packets=[raw[606+offsets[y]:606+offsets[y+1]] for y in range(240)]
                base=0x15924 if index%2==0 else 0x1ab42
                external[base:base+len(raw)]=raw;write_memory(emu,'SPIRAM',base,raw)
                for y,packet in enumerate(packets):receive(packet,base+606,y!=0,number=y)
                assert emu.memory('SPIRAM',0,len(external))==external
                native.append(dict(source=str(path.relative_to(ROOT)),rows=240,bytes=sum(map(len,packets)),packet_stream_sha256=sha256(b''.join(packets)).hexdigest()))
                print(f'PASS: sequential raw field {path.stem}',flush=True)
        for start,value in guards:assert emu.memory('SRAM',start,len(value))==value,('Source/LUT/stack guard',hex(start))
    assert hashes=={p:h(ROOT/p) for p in paths} and h(kernel)==kernel_hash
    report=dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=kernel_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        valid_cases=len(valid),invalid_cases=len(invalid),timed_calls=len(results),results=results,native_fields=native,
        native_rows=sum(r['rows'] for r in native),length_cache_required=False,source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,
        invalid_mask_header_only=True,external_memory_unchanged=True,active_spi_pixel_overlap_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True)
    p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true');main(p.parse_args())
