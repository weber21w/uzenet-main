#!/usr/bin/env python3
"""Check write-first SPI transport, count-prefixed packets and boundary chains.

The 16-clock path is executed in native AVR emulation; board timing remains
unqualified. A 15-clock negative control must expose collisions and bad data.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from emulator import Emulator
from repeat_frame_format import BASE,STRIDE,rows
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def trace(emu):
    info=emu.command('MEM_TRACE STATUS');assert info['first_seq']==0 and info['count']<info['capacity']
    events=[];seq=0
    while len(events)<info['count']:
        page=emu.command(f'MEM_TRACE READ {seq} 128');assert page['events'];events+=page['events'];seq=page['next_seq']
    return events


def main(args):
    assert args.period in (15,16,17)
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/spi_pipeline.S','src/sparse_prefetch.S','tests/spi_pipeline_fixture.S')
    name=f'spi-pipeline-{args.period}'
    elf,symbols=build(args,name,(*sources,str(kernel)),('-Wl,-Tdata=0x800900',f'-DSPY_PIPELINE_PERIOD={args.period}'))
    directory=elf.parent;a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-repeat-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=(*sources,'tools/check_spi_pipeline.py','tools/repeat_frame_format.py','tools/repeat_format.py','tools/sparse_format.py',
           'tools/check_fat.py','tools/emulator.py',*(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};kernel_hash=h(kernel)
    data=bytearray((i*73+(i>>3)*17+(i>>9)*59+0x51)&255 for i in range(0x20000))
    results=[];fields=[];negative=args.period==15;cursor=0
    run=directory/'run';run.mkdir(exist_ok=True);dump=run/'coderom.bin'
    if not dump.exists():dump.symlink_to('/dev/null')
    with Emulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(n):
            emu.command(f'RUN_TO {symbols[n]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[n]//2
        stop('receiver_ready');write_memory(emu,'SPIRAM',0,data);guards=[]
        for start,size in ((0x100,2048),(a('receiver_lut'),1025),(a('receiver_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            guard=bytes((i*31+19)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,guard);guards.append((start,guard))
        def invoke(kind,address,count=0,packet=None,timed=True):
            nonlocal cursor
            stop('receiver_run');write_memory(emu,'SRAM',a('receiver_kind'),bytes([kind,address>>16])+struct.pack('<H',address&65535)+bytes([count]))
            old=bytes((i*53+29)&255 for i in range(128));write_memory(emu,'SRAM',a('receiver_buffer'),old)
            if not kind%2:cursor=address
            is_packet=kind>=2;accepted=(14<=packet[0]<=100 and not packet[0]%2) if is_packet else 1<=count<=128
            n=(packet[0] if accepted else 0) if is_packet else count
            if timed:
                entry='spy_spi_pipeline_packet' if is_packet else 'spy_spi_pipeline_read';stop(entry)
                emu.commands(f'WRITE_REG R{r} {(r*37+len(results)*17)&255}' for r in (*range(2,18),19,20,21,23,28,29,30,31))
                before=emu.command('READ_REGS');emu.commands(['MEM_TRACE CLEAR','MEM_TRACE ENABLE'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');emu.command('MEM_TRACE DISABLE')
                for r in (*range(1,18),19,20,21,23,25,28,29,30,31):assert before['regs'][r]==after['regs'][r],('Pipeline ABI',r,kind,count)
                events=trace(emu)
                spi=[(e['mode'],e['abs_cycle']-before['cycle']) for e in events if e['region']=='IO' and e['addr']==0x4e]
                clocks=after['cycle']-before['cycle']
                rx=([17]+([33+args.period*i for i in range(n)] if accepted else [])) if is_packet else ([17+args.period*i for i in range(n)] if accepted else [])
                assert spi==[(mode,c) for c in rx for mode in ('W','R')],('Write-first IO timing',kind,count,spi,rx)
                if not negative and accepted:
                    expected=32+args.period*(n-1)+12 if is_packet else 16+args.period*(n-1)+12
                    assert clocks==expected,(kind,count,clocks,expected)
            stop('receiver_done');actual=emu.memory('SRAM',a('receiver_buffer'),128)
            status=emu.memory('SRAM',a('receiver_status'),3);assert status[0]==(not accepted),(kind,count,status.hex())
            body=(packet[1:1+n] if accepted else b'') if is_packet else (bytes(data[(cursor+i)&0x1ffff] for i in range(n)) if accepted else b'')
            gold=body+old[len(body):];mismatch=actual!=gold;collision=bool(status[2]&64)
            if negative:
                assert accepted
                assert (not mismatch and not collision) if n==1 else (mismatch and collision),(n,'Negative control',mismatch,collision)
            else:assert actual==gold and not collision,('Pipeline bytes/guard/collision',kind,count,n,actual[:16].hex(),gold[:16].hex(),status.hex())
            if is_packet:assert status[1]==(n if accepted else 0)
            else:assert status[1]==count
            if accepted:cursor=(cursor+len(body)+int(is_packet))&0x1ffff
            elif is_packet:cursor=(cursor+1)&0x1ffff
            if timed:results.append(dict(kind=kind,address=address,count=count,accepted=accepted,packet_bytes=n if accepted else 0,
                                         clocks=clocks,collision=collision,data_mismatch=mismatch,received_bytes=len(body)))
        if negative:
            for n in (1,2,3,128):invoke(0,0x1fff8,n)
        else:
            counts=(0,1,2,127,128,129,255) if args.quick else range(256)
            for n in counts:
                invoke(0,0x1fff8,n)
                if not 1<=n<=128:invoke(1,0x1fff8,7)
            for address in (0,0xff,0xfff8,0x10000,0x1fff8):
                for n in (1,2,127,128):invoke(0,address,n)
            for address in (0x7ff0,0xfff8,0x1fff8):
                for replay in range(2):
                    for n in ((1,2,127,128) if args.quick else range(1,129)):invoke(0 if n==1 else 1,address,n)
                print(f'PASS: write-first block chains at {address:05x}',flush=True)
            packets=[bytes([n])+bytes((i*73+n*17)&255 for i in range(n)) for n in range(14,101,2)]
            if args.quick:packets=packets[:2]+packets[-2:]
            for address in (0x7ff0,0xfff8,0x1fff8):
                stream=b''.join(packets)
                for i,v in enumerate(stream):data[(address+i)&0x1ffff]=v
                write_memory(emu,'SPIRAM',0,data)
                for replay in range(2):
                    for i,p in enumerate(packets):invoke(2 if not i else 3,address,packet=p)
            for n in range(256):
                if 14<=n<=100 and not n%2:continue
                if args.quick and n not in (0,13,15,101,255):continue
                data[0x1fff8]=n;write_memory(emu,'SPIRAM',0x1fff8,bytes([n]));invoke(2,0x1fff8,packet=bytes([n]))
            if not args.quick:
                for index,path in enumerate(archives):
                    raw=path.read_bytes();base=BASE+STRIDE*(index%2);data[base:base+len(raw)]=raw;write_memory(emu,'SPIRAM',base,raw)
                    packets=[bytes([len(p)])+p for p,pal in rows(raw,2)]
                    for y,p in enumerate(packets):invoke(2 if not y else 3,base+606,packet=p,timed=False)
                    fields.append(dict(source=str(path.relative_to(ROOT)),rows=240,packet_stream_sha256=sha256(b''.join(packets)).hexdigest()))
                    print(f'PASS: write-first native packet stream {path.stem}',flush=True)
        assert emu.memory('SPIRAM',0,len(data))==data
        for start,guard in guards:assert emu.memory('SRAM',start,len(guard))==guard,('Guard',hex(start))
    assert hashes=={p:h(ROOT/p) for p in paths} and h(kernel)==kernel_hash
    report=dict(passed=True,scope=__doc__,period=args.period,sources=hashes,kernel_spiram_sha256=kernel_hash,
                fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),results=results,timed_calls=len(results),fields=fields,
                native_rows=sum(r['rows'] for r in fields),out_before_in_verified=True,source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,
                external_memory_unchanged=True,maximum_block_bytes=128,maximum_packet_bytes=100,negative_control=negative,
                negative_collisions=sum(r['collision'] for r in results),physical_board_qualified=False,raster_overlap_qualified=False,
                datasheet='https://ww1.microchip.com/downloads/en/DeviceDoc/doc2593.pdf',datasheet_sections=['16.2','16.5'])
    write_if_changed(directory/('negative-control.json' if negative else 'quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--period',type=int,default=16);p.add_argument('--quick',action='store_true');main(p.parse_args())
