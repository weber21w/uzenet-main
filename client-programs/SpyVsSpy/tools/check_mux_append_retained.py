#!/usr/bin/env python3
"""Verify guarded immutable caches and native foreground append updates.

Original ROM/CPU/PPU inputs drive initialization, retained updates and planning.
Every emitted row is reconstructed using its actual cache pointer/refill writes
and compared with the independent source image. Streaming/full-cache cases use
the complete native fallback. This is not a live deadline or final allocator.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from audit_mux_plan import package
from check_fat import build,write_memory
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse,to_sparse,HEADER
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from mux_shared_format import plan
from generate_mux_unique_row import generate as generate_unique_row
from mux_unique_format import plan as unique_plan
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed

STAGE,END=0x28200,0x2de7c


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def verify(data,field):
    assert data[:5]==b'MUXR\2' and len(data)==23775
    assert data[5:7]==field[HEADER+5:HEADER+7] and data[16:48]==field[HEADER+16:HEADER+48]
    raw=to_sparse(field);offsets=struct.unpack_from('<241H',raw,64)
    assert data[64:124]==raw[546:606]
    cache=bytearray(data[124:1695]);used=int.from_bytes(data[56:58],'little')
    guarded=data[55]==1
    if guarded:assert data[54]==0 and used<=1536 and used%4==0 and cache[1536:]==bytes(35)
    for y in range(240):
        at=1695+y*92;read,mask,write=struct.unpack_from('<HIH',data,at)
        read-=0x400;write-=0x400
        assert mask.bit_count()<=16
        packet=bytearray(mask.to_bytes(4,'little'));body=data[at+8:at+92];i=0;refill=bytearray()
        start=read
        for cell in range(32):
            record=body[i:i+(3 if cell%2 else 2)];i+=len(record)
            if mask>>cell&1:
                assert 0<=read and read+4<=1536
                packet+=cache[read:read+4];read+=4
            else:packet+=record[:2]
            if cell%2:refill.append(record[-1])
            elif cell and mask>>cell&1:refill.append(record[0])
        refill+=body[i:]
        assert bytes(packet)==raw[606+offsets[y]:606+offsets[y+1]],(y,'actual cache/row pixels')
        assert 0<=write and write+len(refill)<=1571
        if guarded:
            assert write==1536 and refill==bytes(len(refill)) and read<=used
        else:
            for n,b in enumerate(refill):
                if start<=write+n<read:assert b==cache[write+n]
        cache[write:write+len(refill)]=refill
    if guarded:assert cache==data[124:1695]
    elif data[55]==2:
        chosen=unique_plan(field);assert chosen['admitted']
        gold=bytearray(package(field,chosen));gold[4]=2;gold[54]=1;gold[55]=2
        assert data==gold,'native unique/lifetime plan differs from reference'
    else:
        chosen=plan(field);gold=bytearray(package(field,chosen));gold[4]=2;gold[54]=int(chosen['refill_bytes']!=0)
        assert data==gold


def main(args):
    frames,bindings,rom_hash=corpus(args.reference)
    if args.match:frames=[r for r in frames if args.match in r['name']]
    if args.limit:frames=frames[:args.limit]
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    kernel=Path(args.kernel).resolve()/'spiram.s'
    generated=generate_unique_row()
    sources=('src/mux_unique_stream.S','src/mux_unique_init_core.S','src/mux_unique_field.S',str(generated),
        'src/mux_guard_plan.S','src/mux_append_retained.S','src/mux_retained_field.S','src/sparse_retained_packet.S',
        'src/mux_dictionary.S','src/mux_stream_init.S','src/mux_stream_row.S','src/mux_interleave.S',
        'src/sparse_retained.S','src/sparse_decode.S','src/sparse_dirty_field.S','src/sparse_patch_row.S',
        'src/sparse_oam_cell.S','src/sparse_row_admit.S','src/sparse_oam_line.S','src/sparse_encode.S','src/direct_split.S',
        'tests/mux_append_retained_fixture.S',str(kernel))
    elf,syms=build(args,'mux-append-retained',sources,('-I../src','-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',))
    directory=elf.parent;info=directory/'fixture.properties'
    write_if_changed(info,'name=Spy foreground append test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(info)],
                   cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    paths=(*sources,'src/mux_unique_stream.h','src/mux_stream_init.S','src/mux_stream_row.S','tools/generate_mux_unique_row.py',
        'data/native/mux-unique/row.json','src/mux_append_retained.h','src/mux_foreground.S','src/mux_native_field.S','src/mux_complete_field.S',
        'src/mux_foreground.h','src/mux_plan.h','src/mux_stream_plan.h','src/sparse_retained.h','src/sparse_dirty_field.h',
        'src/sparse_dirty.h','src/sparse_admit.h','src/sparse_config.h','src/sparse_line.S','src/resident_state.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_retained_plan_fixture.S','tests/mux_foreground_fixture.S',
        'tools/check_mux_append_retained.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'tools/mux_native_inputs.py','tools/mux_shared_format.py','tools/mux_format.py','tools/mux_unique_format.py','tools/audit_mux_plan.py',
        'tools/check_sparse_frame.py','tools/check_sparse.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'data/SpyVsSpy.dat','data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/sparse/pair-vertices.bin')
    hashes={p:h(ROOT/p) for p in paths}
    run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    guards=[(a('mux_hot_guard'),bytes((i*37+19)&255 for i in range(416))),
        (a('mux_audio_guard'),bytes((i*43+7)&255 for i in range(24))),
        (a('__bss_end'),bytes((i*17+39)&255 for i in range(0x400-a('__bss_end')))),
        (0x400+278,bytes((i*53+17)&255 for i in range(0x1000-0x400-278)))]
    results=[]
    def field(cpu,video):
        ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
        return from_sparse(expected_frame(tiles,cpu,ppu))
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        def source(cpu,video):
            write_memory(emu,'SPIRAM',0x10000,cpu);write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',a('spy_sparse_oam'),cpu[0x200:0x300])
        def invoke(kind,cpu,method=0):
            stop('mux_prepare_run')
            write_memory(emu,'SRAM',a('mux_prepare_kind'),bytes([kind,*cpu[:2],0]))
            write_memory(emu,'SRAM',a('mux_retained_method'),bytes([method]))
            name={1:'spy_mux_build_guard_retained_field',2:'spy_mux_append_retained_field',
                  3:'spy_mux_increment_retained_field',4:'spy_mux_guard_plan'}.get(method,
                'spy_sparse_retained_init' if kind==0 else 'spy_sparse_retained_update')
            stop(name)
            emu.commands(f'WRITE_REG R{r} {(r*37+method*13)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS');ret=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            emu.command(f'RUN_TO {ret}');emu.wait();after=emu.command('READ_REGS')
            assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29)) and after['sp']==before['sp']+2
            stop('mux_prepare_done')
            for address,data in guards:assert emu.memory('SRAM',address,len(data))==data,hex(address)
            return after['regs'],after['cycle']-before['cycle']
        stop('mux_prepare_ready')
        write_memory(emu,'SPIRAM',0,bytes((i*53+19)&255 for i in range(0x40000)))
        write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
        for address,data in guards:write_memory(emu,'SRAM',address,data)
        for base in frames:
            cpu,video=bytearray(base['cpu']),bytearray(base['video']);source(cpu,video)
            assert invoke(0,cpu)[0][24]==0
            assert invoke(1,cpu,1)[0][24]==0
            old=emu.memory('SPIRAM',0x18000,23775);verify(old,base['field'])
            original_guard=old[55]==1
            before=emu.memory('SPIRAM',0,0x40000)
            regs,_=invoke(1,cpu,4)
            assert regs[24]==(0 if original_guard else 2) and emu.memory('SPIRAM',0,0x40000)==before
            record=next((i for i in range(64) if cpu[0x200+i*4]<239 and cpu[0x203+i*4]<248),0)
            for step in ('noop','sprite-tile','sprite-x','sprite-flip','background','palette','restore'):
                if step=='sprite-tile':cpu[0x201+record*4]^=1
                elif step=='sprite-x':cpu[0x203+record*4]=(cpu[0x203+record*4]+1)&255
                elif step=='sprite-flip':cpu[0x202+record*4]^=64
                elif step=='background':video[(cpu[0]&1)*1024]^=1
                elif step=='palette':video[2049]^=1
                elif step=='restore':cpu[:],video[:]=base['cpu'],base['video']
                current=field(cpu,video);source(cpu,video);assert invoke(1,cpu)[0][24]==0
                before=bytearray(emu.memory('SPIRAM',0,0x40000));old_used=int.from_bytes(old[56:58],'little')
                regs,clocks=invoke(1,cpu,3)
                assert regs[24]==0 and regs[22]|regs[23]<<8==23775,(base['name'],step,'status',regs[24])
                actual=emu.memory('SPIRAM',0x18000,23775);verify(actual,current)
                external=emu.memory('SPIRAM',0,0x40000)
                if regs[20]==0:
                    assert old[55]==actual[55]==1
                    assert actual[124:124+old_used]==old[124:124+old_used]
                    assert int.from_bytes(actual[56:58],'little')>=old_used
                    for start,end in ((STAGE,END),(0x18000,0x18000+23775),(0x15924,0x15925)):
                        before[start:end]=external[start:end]
                else:
                    assert regs[20]==1
                    for start,end in ((STAGE,END),(0x2e000,0x2e1e2),(0x15924,0x18000),(0x18000,0x18000+23775),(0x1dd00,0x1e623)):
                        before[start:end]=external[start:end]
                assert external==before,(base['name'],step,'SPI outside admitted arenas')
                archive=directory/'plans'/(base['name']+'--'+step+'.mux');write_if_changed(archive,actual)
                results.append(dict(name=base['name'],step=step,mode=regs[20],rows=regs[21],cycles=clocks,
                    guarded=actual[55]==1,allocated_before=old_used,allocated_after=int.from_bytes(actual[56:58],'little'),
                    plan_file=str(archive.relative_to(ROOT)),plan_sha256=h(archive)))
                old=actual
                print(f"PASS: native FG append {base['name']} {step}: mode{regs[20]}, {clocks} clocks",flush=True)
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),properties_sha256=h(info),
        source_cases=len(frames),cases=len(results),results=results,candidate_base=STAGE,candidate_end=END,unique_end=0x2e1e2,
        host_plans_supplied=False,host_dirty_masks_supplied=False,native_fg_append_implemented=True,
        cache_reclamation_implemented=False,live_update_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'));p.add_argument('--limit',type=int)
    p.add_argument('--match')
    main(p.parse_args())
