#!/usr/bin/env python3
"""Verify native v2 metadata/offset/count validation and atomic error handling.

Every declared row boundary is checked against its real SPI count prefix. This
does not validate packet masks/pixels or qualify active streaming/game cadence.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from emulator import Emulator
from repeat_frame_format import BASE,STRIDE,PAYLOAD,MAX_PAYLOAD,rows
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def view(raw):return raw[546:606]+raw[16:48]+raw[5:7]+raw[10:12]


def generated(seed,counts):
    raw=bytearray(seed[:606]);payload=bytearray();offsets=[0]
    for y,count in enumerate(counts):
        assert 14<=count<=100 and not count%2
        if count<68:
            explicit=(count-12)//2;repeat=((1<<32)-1)^((1<<explicit)-1)
            packet=b'\xff'*4+bytes(4)+repeat.to_bytes(4,'little')+bytes((i*73+y*17)&255 for i in range(explicit*2))
        else:
            fg=(count-68)//2;packet=((1<<fg)-1).to_bytes(4,'little')+bytes((i*73+y*17)&255 for i in range(count-4))
        assert len(packet)==count
        payload+=bytes([count])+packet;offsets.append(len(payload))
    assert len(counts)==240 and len(payload)<=MAX_PAYLOAD
    struct.pack_into('<H',raw,10,len(payload));struct.pack_into('<241H',raw,64,*offsets)
    raw[5:7]=bytes([0xf7,0xff]);raw[16:48]=bytes((i*17+127)&255 for i in range(32))
    raw[546:606]=bytes((i*53+19)&255 for i in range(60));raw+=payload
    assert len(list(rows(raw,2)))==240
    return bytes(raw)


def main(args):
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/repeat_view.S','tests/repeat_view_fixture.S')
    elf,symbols=build(args,'repeat-view',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    directory=elf.parent;a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=(*sources,'src/sparse_config.h','src/sparse_repeat_frame.h','src/sparse_view.h','tools/check_repeat_view.py',
           'tools/check_fat.py','tools/emulator.py','tools/repeat_frame_format.py','tools/repeat_format.py','tools/sparse_format.py',
           *(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};kernel_hash=h(kernel)
    cases=[(p.stem,field,p.read_bytes(),0) for p in archives for field in (0,1)]
    seed=archives[0].read_bytes()
    for name,counts in (('all-counts',[14+2*(y%44) for y in range(240)]),('minimum',[14]*240),('maximum',[100]*128+[68]*112)):
        raw=generated(seed,counts);write_if_changed(directory/(name+'.bin'),raw)
        cases.extend((name,field,raw,0) for field in (0,1))
    for offset in range(241):
        raw=bytearray(seed);raw[64+offset*2+1]^=64;cases.append((f'offset-{offset}',offset%2,bytes(raw),1))
    for offset in (*range(5),7,8,9,12,13,14,15,*range(48,64)):
        raw=bytearray(seed);raw[offset]^=1;cases.append((f'header-{offset}',offset%2,bytes(raw),1))
    for length in (0,3599,MAX_PAYLOAD+1,65535):
        raw=bytearray(seed);struct.pack_into('<H',raw,10,length);cases.append((f'payload-{length}',length%2,bytes(raw),1))
    for span in (0,14,16,102,103,65535):
        raw=bytearray(seed);struct.pack_into('<H',raw,66,span);cases.append((f'first-span-{span}',0,bytes(raw),1))
    for n in range(256):
        if n==seed[606]:continue
        raw=bytearray(seed);raw[606]=n;cases.append((f'prefix-value-{n}',n%2,bytes(raw),1))
    offsets=struct.unpack_from('<241H',seed,64)
    for y in range(240):
        raw=bytearray(seed);raw[606+offsets[y]]^=2;cases.append((f'prefix-row-{y}',y%2,bytes(raw),1))
    # Consistent odd row spans can still cross the declared payload bound.
    raw=bytearray(seed);struct.pack_into('<H',raw,10,len(seed)-606-2);cases.append(('declared-end-before-last-row',0,bytes(raw),1))
    raw=bytearray(seed);struct.pack_into('<H',raw,10,len(seed)-606+2);cases.append(('final-offset-mismatch',1,bytes(raw),1))
    for field in (2,3,127,255):cases.append((f'field-{field}',field,seed,2))
    if args.quick:cases=cases[:2]+[c for c in cases if c[0] in ('minimum','maximum','prefix-row-0','prefix-row-239','field-255','final-offset-mismatch')]
    results=[];source=bytes((i*73+19)&255 for i in range(2048));lut=bytes((i*53+7)&255 for i in range(1025))
    external=bytearray((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000))
    run=directory/'run';run.mkdir(exist_ok=True);dump=run/'coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
        stop('repeat_view_ready');write_memory(emu,'SRAM',0x100,source);write_memory(emu,'SRAM',0x900,lut)
        write_memory(emu,'SPIRAM',0,external);guards=[]
        for start,size in ((a('repeat_view_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            guard=bytes((i*31+19)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,guard);guards.append((start,guard))
        for number,(name,field,raw,status) in enumerate(cases):
            stop('repeat_view_run');base=BASE+STRIDE*(field==1)
            external[base:base+len(raw)]=raw;write_memory(emu,'SPIRAM',base,raw)
            old=bytes((i*37+number)&255 for i in range(96));scratch=bytes((i*53+number)&255 for i in range(278))
            write_memory(emu,'SRAM',a('repeat_view_cache'),old);write_memory(emu,'SRAM',a('repeat_view_rows'),scratch)
            write_memory(emu,'SRAM',a('repeat_view_field'),bytes([field]));stop('spy_repeat_view_load')
            emu.commands(f'WRITE_REG R{r} {(r*37+number*17)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            assert after['regs'][24]==status,(name,'Status',after['regs'][24],status)
            for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
            assert emu.memory('SRAM',a('repeat_view_cache'),96)==(old if status else view(raw)),(name,'View')
            assert after['regs'][22]+256*after['regs'][23]==(0 if status else len(raw)-606),(name,'Returned payload')
            stop('repeat_view_done')
            assert emu.memory('SRAM',a('repeat_view_rows'),278)==scratch,(name,'Raw-row storage')
            assert emu.memory('SRAM',0x100,2048)==source and emu.memory('SRAM',0x900,1025)==lut
            results.append(dict(name=name,field=field,status=status,cycles=after['cycle']-before['cycle']))
            if number%64==0:print(f'PASS: native repeat view {number+1}/{len(cases)}',flush=True)
        assert emu.memory('SPIRAM',0,len(external))==external
        for start,guard in guards:assert emu.memory('SRAM',start,len(guard))==guard,('Guard',hex(start))
    assert hashes=={p:h(ROOT/p) for p in paths} and kernel_hash==h(kernel)
    report=dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=kernel_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
                results=results,valid_calls=sum(r['status']==0 for r in results),error_calls=sum(r['status']!=0 for r in results),
                native_fields=23,view_bytes=96,caller_scratch_bytes=0,header_stack_bytes=64,raw_row_bytes_preserved=278,
                source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,error_destination_unchanged=True,external_memory_unchanged=True,
                row_offsets_and_prefixes_validated=True,old_pending_stream_abandoned=True,field_immutability_required=True,
                packet_contents_validated=False,active_raster_integrated=False,production_deadline_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--emulator',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true');main(p.parse_args())
