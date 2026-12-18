#!/usr/bin/env python3
"""Verify native lossless repeat packets against raw native field rows.

This qualifies an encoder, not a live repeat-packet reader or raster. The
legacy packet is kept whenever the added header would not save bytes.
"""
import argparse
from hashlib import sha256
import json
import struct
from check_fat import build,write_memory
from check_packet_receiver import inputs
from emulator import Emulator
from repeat_format import encode,expand
from sparse_format import unpack
from rom import ROOT,write_if_changed


def h(p):return sha256(p.read_bytes()).hexdigest()


def main(args):
    sources=('src/sparse_repeat.S','tests/repeat_fixture.S')
    elf,symbols=build(args,'sparse-repeat',sources,('-I..','-Wl,-Tdata=0x800900'))
    directory=elf.parent;a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=(*sources,'src/sparse_config.h','tools/check_sparse_repeat.py','tools/repeat_format.py','tools/check_packet_receiver.py',
           'tools/check_pair_receiver.py','tools/sparse_format.py','tools/check_fat.py','tools/emulator.py',*(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:h(ROOT/p) for p in paths};rows=[];valid,invalid=inputs()
    for number,raw in enumerate(valid):
        for pal in (bytes(16),bytes(i%4 for i in range(16))):rows.append((f'packet-{number}',raw,pal,len(raw),True))
    for full in (False,True):
        mask=0xffff if full else 0
        raw=mask.to_bytes(4,'little')+bytes(64+2*mask.bit_count())
        for pal in (bytes(16),bytes(i%4 for i in range(16))):rows.append(('uniform',raw,pal,len(raw),True))
    field_rows={}
    if not args.quick:
        for path in archives:
            raw=path.read_bytes();offsets=struct.unpack_from('<241H',raw,64);field_rows[path.stem]=[]
            for y in range(240):
                packet=raw[606+offsets[y]:606+offsets[y+1]];packed_pal=raw[546+y//16*4:550+y//16*4]
                pal=bytes((packed_pal[i//4]>>(i%4*2))&3 for i in range(16))
                rows.append((path.stem,packet,pal,len(packet),True))
    else:rows=rows[:4]+rows[-4:]
    for count in range(256):
        if count<68 or count>100 or count%2:rows.append(('bad-length',bytes(68),bytes(16),count,False))
    for raw in invalid:rows.append(('bad-mask',raw,bytes(16),100,False))
    for count in range(70,101,2):rows.append(('length-mismatch',bytes(100),bytes(16),count,False))
    results=[];repeated=0;source=bytes((i*73+19)&255 for i in range(2048))
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'run') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}');emu.wait();assert emu.command('READ_REGS')['pc']&0x7fff==symbols[name]//2
        stop('repeat_ready');write_memory(emu,'SRAM',0x100,source)
        guard=bytes((i*31+7)&255 for i in range(16));write_memory(emu,'SRAM',a('repeat_guard'),guard)
        for number,(name,raw,pal,length,accepted) in enumerate(rows):
            stop('repeat_run');workspace=bytearray((i*37+number)&255 for i in range(278));workspace[:len(raw)]=raw;workspace[256:272]=pal
            before_ws=bytes(workspace);write_memory(emu,'SRAM',a('repeat_workspace'),workspace);write_memory(emu,'SRAM',a('repeat_length'),bytes([length]))
            stop('spy_sparse_repeat');emu.commands(f'WRITE_REG R{r} {(r*53+number*17)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],('Repeat ABI',number,r)
            stop('repeat_done');state=emu.memory('SRAM',a('repeat_workspace'),278);status=emu.memory('SRAM',a('repeat_result'),3)
            if not accepted:
                assert status==b'\1\0\0' and state==before_ws,('Atomic repeat error',number,status.hex())
            else:
                expected=encode(raw,pal);assert expand(expected)==raw and unpack(expand(expected))==unpack(raw)
                assert status==bytes([0,len(expected),int(expected!=raw)]),(number,status.hex(),len(expected))
                workspace[:len(expected)]=expected;workspace[128:128+len(raw)]=raw
                assert state==workspace,('Native repeat bytes/workspace',number,name,state[:24].hex(),expected[:24].hex())
                repeated+=expected!=raw
                if name in field_rows:field_rows[name].append((len(raw),len(expected)))
            assert emu.memory('SRAM',a('repeat_guard'),16)==guard
            results.append(dict(name=name,accepted=accepted,old_bytes=length,new_bytes=status[1],clocks=after['cycle']-before['cycle']))
            if number%256==0:print(f'PASS: native repeat encoder {number+1}/{len(rows)}',flush=True)
        assert emu.memory('SRAM',0x100,2048)==source
    assert hashes=={p:h(ROOT/p) for p in paths}
    fields=[dict(name=name,rows=len(v),old_payload=sum(a for a,b in v),repeat_payload=sum(b for a,b in v)) for name,v in field_rows.items()]
    report=dict(passed=True,scope=__doc__,sources=hashes,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        cases=len(rows),valid_calls=sum(r['accepted'] for r in results),invalid_calls=sum(not r['accepted'] for r in results),
        compressed_calls=repeated,fields=fields,results=results,repeat_header_bytes=12,max_packet_bytes=100,
        source_ram_bytes_preserved=2048,legacy_fallback_lossless=True,live_repeat_raster_implemented=False,active_spi_overlap_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.quick else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--kernel');p.add_argument('--avr-prefix',default='avr-');p.add_argument('--quick',action='store_true');main(p.parse_args())
