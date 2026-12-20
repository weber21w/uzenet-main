#!/usr/bin/env python3
"""Verify native SPRS metadata validation and the 246-byte scanout cache.

Checks offsets/lengths and metadata, not the pixel payload's masks. The source
field must remain immutable through the two-pass load. No active raster,
publication cadence, audio/UART or complete gameplay integration is qualified.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build,write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed

BASE=0x15924;STRIDE=21022


def expected(raw):
    offsets=struct.unpack_from('<241H',raw,64)
    lengths=[b-a for a,b in zip(offsets,offsets[1:])]
    counts=[(v-68)//2 for v in lengths]
    assert all(0<=c<=16 and v==68+c*2 for c,v in zip(counts,lengths))
    bits=sum(v<<(i*5) for i,v in enumerate(counts))
    return bits.to_bytes(150,'little')+raw[546:606]+raw[16:48]+raw[5:7]+raw[10:12],bytes(lengths)


def main(args):
    kernel=Path(args.kernel).resolve()/'spiram.s'
    sources=('src/sparse_schedule.S','src/sparse_prefetch.S','tests/schedule_fixture.S')
    elf,symbols=build(args,'sparse-schedule',(*sources,str(kernel)),('-Wl,-Tdata=0x800900',))
    directory=elf.parent;a=lambda n:symbols[n]&65535
    archives=sorted((ROOT/'data/tests/sparse-frame/fields').glob('*.bin'));assert len(archives)==23
    paths=(*sources,'src/sparse_schedule.h','src/sparse_config.h','src/sparse_frame.h','tools/check_sparse_schedule.py','tools/emulator.py','tools/check_fat.py',
        *(str(p.relative_to(ROOT)) for p in archives))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    external=bytearray((i*73+(i>>3)*17+0x51)&255 for i in range(0x20000));results=[];faults=[];getters=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('schedule_ready');write_memory(emu,'SPIRAM',0,external);guards=[]
        for start,size in ((0x100,2048),(a('schedule_lut'),1025),(a('schedule_guard'),16),(a('__bss_end'),0x1000-a('__bss_end'))):
            value=bytes((i*31+19)&255 for i in range(start,start+size));write_memory(emu,'SRAM',start,value);guards.append((start,value))
        seed=bytes((i*53+7)&255 for i in range(246));length_seed=bytes((i*17+11)&255 for i in range(240))
        def invoke(kind,frame=0,y=0,cache=seed):
            stop('schedule_run');write_memory(emu,'SRAM',a('schedule_cache'),cache)
            write_memory(emu,'SRAM',a('schedule_lengths'),length_seed)
            write_memory(emu,'SRAM',a('schedule_kind'),bytes([kind,frame,y]))
            entry='spy_sparse_schedule_length' if kind else 'spy_sparse_schedule_load'
            stop(entry);emu.commands([f'WRITE_REG R{r} {(r*37+len(results)*19)&255}' for r in (*range(2,18),28,29)])
            before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],('ABI',entry,r)
            if kind:
                for r in (26,27):assert before['regs'][r]==after['regs'][r],('Getter X',r)
            elapsed=after['cycle']-before['cycle'];stop('schedule_done')
            return (emu.memory('SRAM',a('schedule_status'),1)[0],int.from_bytes(emu.memory('SRAM',a('schedule_returned'),2),'little'),
                emu.memory('SRAM',a('schedule_cache'),246),emu.memory('SRAM',a('schedule_lengths'),240),elapsed)
        def install(raw,frame):
            address=BASE+frame*STRIDE
            external[address:address+len(raw)]=raw;write_memory(emu,'SPIRAM',address,raw)
        for p in archives:
            raw=p.read_bytes();gold,lengths=expected(raw)
            for frame in (0,1):
                install(raw,frame)
                for replay in range(2):
                    status,payload,cache,actual,clocks=invoke(0,frame)
                    assert status==0 and payload==len(raw)-606 and cache==gold and actual==lengths,(p.stem,frame,'Metadata')
                    assert emu.memory('SRAM',a('schedule_lookup_status'),1)==b'\0'
                    results.append(dict(name=p.stem,frame=frame,replay=replay,load_function_cycles=clocks,cache_sha256=sha256(cache).hexdigest()))
            print(f'PASS: native field schedule {p.stem}',flush=True)
        # Exercise every five-bit value/alignment through the loader itself,
        # and preserve all bits of source colors/control/mask. Pixel payload
        # validation is deliberately outside this metadata API's contract.
        generated=bytearray(archives[0].read_bytes()[:606]);offsets=[0]
        for y in range(240):offsets.append(offsets[-1]+68+2*(y%17))
        struct.pack_into('<241H',generated,64,*offsets)
        struct.pack_into('<H',generated,10,offsets[-1])
        generated[5:7]=bytes([0xf7,0xff]);generated[16:48]=bytes((i*17+127)&255 for i in range(32))
        generated[546:606]=bytes((i*53+19)&255 for i in range(60))
        generated+=bytes(offsets[-1]);gold,lengths=expected(generated)
        write_if_changed(directory/'generated-metadata-field.bin',bytes(generated))
        for frame in (0,1):
            install(generated,frame)
            for replay in range(2):
                status,payload,cache,actual,clocks=invoke(0,frame)
                assert status==0 and payload==offsets[-1] and cache==gold and actual==lengths
                results.append(dict(name='generated-counts',frame=frame,replay=replay,load_function_cycles=clocks,cache_sha256=sha256(cache).hexdigest()))
        raw=bytearray(archives[-1].read_bytes());mutations=[]
        for offset in (*range(5),7,8,9,12,13,14,15,*range(48,64)):
            changed=bytearray(raw);changed[offset]^=1;mutations.append((f'header-{offset}',changed))
        for size in (0,16318,20418,65535):
            changed=bytearray(raw);struct.pack_into('<H',changed,10,size);mutations.append((f'payload-{size}',changed))
        for y in range(241):
            changed=bytearray(raw);offset=64+y*2
            struct.pack_into('<H',changed,offset,struct.unpack_from('<H',changed,offset)[0]^1)
            mutations.append((f'offset-{y}',changed))
        for value in (0,66,102,65534):
            changed=bytearray(raw);struct.pack_into('<H',changed,66,value);mutations.append((f'first-length-{value}',changed))
        changed=bytearray(raw);struct.pack_into('<H',changed,544,struct.unpack_from('<H',changed,544)[0]+2)
        mutations.append(('final-payload-mismatch',changed))
        for name,changed in mutations:
            install(changed,0);status,payload,cache,lengths,clocks=invoke(0)
            assert status==1 and payload==0 and cache==seed and lengths==length_seed,(name,'Atomic failure')
            assert emu.memory('SPIRAM',BASE,606)==changed[:606]
            faults.append(dict(name=name,status=status,function_cycles=clocks))
        for frame in (2,255):
            status,payload,cache,lengths,clocks=invoke(0,frame)
            assert status==2 and payload==0 and cache==seed and lengths==length_seed
            faults.append(dict(name=f'argument-{frame}',status=status,function_cycles=clocks))
        for y in range(8):
            for count in range(32):
                packed=bytearray(seed);bits=int.from_bytes(packed[:150],'little');bits=(bits&~(31<<(y*5)))|(count<<(y*5));packed[:150]=bits.to_bytes(150,'little')
                status,value,cache,lengths,clocks=invoke(1,y=y,cache=packed)
                assert cache==packed and lengths==length_seed
                assert (status,value)==((0,68+2*count) if count<=16 else (1,0)),(y,count,status,value)
                getters.append(dict(y=y,count=count,status=status,function_cycles=clocks))
        for y in (240,255):
            status,value,cache,lengths,clocks=invoke(1,y=y)
            assert status==2 and value==0 and cache==seed and lengths==length_seed
            getters.append(dict(y=y,status=status,function_cycles=clocks))
        assert emu.memory('SPIRAM',0,len(external))==external
        for start,value in guards:assert emu.memory('SRAM',start,len(value))==value,('Guard',hex(start))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,sources=hashes,kernel_spiram_sha256=sha256(kernel.read_bytes()).hexdigest(),
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),fixture_uze_sha256=sha256(elf.with_suffix('.uze').read_bytes()).hexdigest(),
        native_fields=len(archives),generated_metadata_layouts=1,valid_load_calls=len(results),validated_row_lookups=len(results)*240,
        cache_bytes=246,packed_length_bytes=150,malformed_or_invalid_loads=len(faults),direct_length_lookups=len(getters),
        source_ram_bytes_preserved=2048,lut_bytes_preserved=1025,external_memory_unchanged=True,
        bad_load_destination_unchanged=True,field_immutability_required=True,
        selected_load_function_cycle_range=[min(v['load_function_cycles'] for v in results),max(v['load_function_cycles'] for v in results)],
        active_raster_integrated=False,field_publication_deadline_qualified=False,results=results,faults=faults,length_cases=getters)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: native schedule cache {len(results)} loads, {len(faults)} errors, {len(getters)} direct lookups')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
