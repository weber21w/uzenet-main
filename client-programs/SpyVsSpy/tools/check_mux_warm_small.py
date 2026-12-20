#!/usr/bin/env python3
"""Verify fixed-ZP warm service preserves AVR cache and all preceding plan bytes.

Original ROM/CPU/PPU inputs drive initialization, retained updates and planning.
Every emitted row is reconstructed using its actual cache pointer/refill writes
and compared with the independent source image. Streaming/full-cache cases use
the complete native fallback. All unchanged row aliases must survive reused
holes; occupancy must equal the published live spans. Every result must also
match the preceding native allocator byte for byte; timing is measured against
its archived run. This is not a live
deadline or completed-game qualification.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
from audit_mux_plan import package
from build_small import build
from frozen_small_fixture import frozen_build
from check_fat import write_memory
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse,to_sparse,HEADER
from mainloop_oracle import WorkEmulator
from mux_native_inputs import corpus
from mux_shared_format import plan
from generate_mux_unique_row import generate as generate_unique_row
from mux_unique_format import plan as unique_plan
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed

STAGE,END=0x28200,0x2de7c
MAP,MAP_END=0x2e200,0x2e230
INDEX,INDEX_END=0x2e240,0x2ec63


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


from check_mux_append_retained import verify


def main(args):
    frames,bindings,rom_hash=corpus(args.reference)
    total_frames=len(frames)
    if args.case_index is not None:
        assert not args.match and not args.limit and 0<=args.case_index<total_frames
        frames=frames[args.case_index:args.case_index+1]
    if args.match:frames=[r for r in frames if args.match in r['name']]
    if args.limit:frames=frames[:args.limit]
    baseline_path=ROOT/'data/tests/mux-idle-retained/report.json'
    baseline=json.loads(baseline_path.read_text())
    assert baseline['passed'] and all(h(ROOT/p)==v for p,v in baseline['sources'].items())
    prior={(r['name'],r['step']):r for r in baseline['results']}
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    kernel=Path(args.kernel).resolve()/'spiram.s'
    generated=generate_unique_row()
    sources=('src/mux_unique_stream.S','src/mux_unique_init_core.S','src/mux_unique_field.S',str(generated),
        'src/mux_guard_plan.S','src/mux_append_retained.S','src/mux_indexed_retained.S','src/mux_warm_retained.S','src/mux_retained_field.S','src/sparse_retained_packet.S',
        'src/mux_dictionary.S','src/mux_stream_init.S','src/mux_stream_row.S','src/mux_interleave.S',
        'src/sparse_retained.S','src/sparse_decode.S','src/sparse_dirty_field.S','src/sparse_patch_row.S',
        'src/sparse_oam_cell.S','src/sparse_row_admit.S','src/sparse_oam_line.S','src/sparse_encode.S','src/direct_split.S',
        'tests/mux_warm_retained_fixture.S',str(kernel))
    directory=ROOT/'data/tests/mux-warm-small';info=directory/'fixture.properties'
    write_if_changed(info,'name=Spy foreground append test\nauthor=Uzebox port project\nyear=2026\nspiram=4\n'
                     +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    elf,syms=frozen_build(args,'mux-warm-small',sources,('-I../src','-Wl,-Tdata=0x800100,--section-start=.noinit=0x800400',),properties=info)
    destination=directory/'frame-parts'/f'{args.case_index:04d}.json' if args.case_index is not None else directory/'report.json'
    if args.resume and destination.exists():
        r=json.loads(destination.read_text())
        if (r.get('passed') and r.get('frame_index')==args.case_index and r.get('fixture_elf_sha256')==h(elf) and
            r.get('fixture_uze_sha256')==h(elf.with_suffix('.uze')) and r.get('properties_sha256')==h(info) and
            all((ROOT/p).is_file() and h(ROOT/p)==v for p,v in r['sources'].items()) and
            all((ROOT/p).is_file() and h(ROOT/p)==v for p,v in r['bindings'].items())):
            print(f'PASS: reused guarded renderer frame {args.case_index}',flush=True);return
    paths=(*sources,'src/mux_unique_stream.h','src/mux_stream_init.S','src/mux_stream_row.S','tools/generate_mux_unique_row.py',
        'data/native/mux-unique/row.json','src/mux_append_retained.h','src/mux_reclaim_retained.h','src/mux_indexed_retained.h','src/mux_warm_retained.h','src/mux_indexed_helpers.inc','tools/check_mux_append_retained.py','src/mux_foreground.S','src/mux_native_field.S','src/mux_complete_field.S',
        'src/mux_foreground.h','src/mux_plan.h','src/mux_stream_plan.h','src/sparse_retained.h','src/sparse_dirty_field.h',
        'src/sparse_dirty.h','src/sparse_admit.h','src/sparse_config.h','src/sparse_line.S','src/resident_state.h',
        'src/ppu_config.h','src/storage_config.h','tests/mux_retained_plan_fixture.S','tests/mux_foreground_fixture.S',
        'tools/check_mux_warm_small.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'tools/mux_native_inputs.py','tools/mux_shared_format.py','tools/mux_format.py','tools/mux_unique_format.py','tools/audit_mux_plan.py',
        'tools/check_sparse_frame.py','tools/check_sparse.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'data/SpyVsSpy.dat','data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/sparse/pair-vertices.bin')
    paths=(*paths,'src/compact_native_helpers.S','src/compact_source_abi.S','src/compact_source_abi.h',
        'tools/native_outline.py','tools/build_outlined.py','tools/generate_compact_native.py',
        'tools/build_lookup.py','tools/build_short.py','tools/build_late.py','tools/build_small.py','tools/native_outline_small.py','tools/verify_native_outline_small.py','tools/native_short_branches.py','tools/native_outline_late.py','tools/verify_native_outline_late.py','tools/generate_rom_lookup_sources.py','src/rom_lookups.S','src/rom_lookups.h','tools/native_hot_state.py','tools/native_edits.py','tools/hot_source_selection.py','tools/native_outline_extended.py',
        str((directory/'base-build.json').relative_to(ROOT)),str((directory/'short-build.json').relative_to(ROOT)),str((directory/'branches/manifest.json').relative_to(ROOT)),str((directory/'lookups/manifest.json').relative_to(ROOT)),str((directory/'late/manifest.json').relative_to(ROOT)),str((directory/'late-build.json').relative_to(ROOT)),str((directory/'small/manifest.json').relative_to(ROOT)),str((directory/'build.json').relative_to(ROOT)),str((directory/'outlined/manifest.json').relative_to(ROOT)),
        str((directory/'hot/manifest.json').relative_to(ROOT)),str((directory/'outlined/manifest.json').relative_to(ROOT)),
        *(str(p.relative_to(ROOT)) for p in sorted((directory/'native').glob('*')) if p.suffix in ('.S','.json')))
    paths=(*paths,'tools/frozen_small_fixture.py',str((directory/'frozen/manifest.json').relative_to(ROOT)))
    hashes={p:h(ROOT/p) for p in paths}
    run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    guards=[(a('mux_hot_guard'),bytes((i*37+19)&255 for i in range(416))),
        (a('mux_audio_guard'),bytes((i*43+7)&255 for i in range(24))),
        (a('__bss_end'),bytes((i*17+39)&255 for i in range(0x400-a('__bss_end')))),
        (0xafb,bytes((i*53+17)&255 for i in range(5))),
        (0xb00,bytes((i*53+17)&255 for i in range(0x1000-0xb00)))]
    assert a('mux_prepare_cache')==0x400 and a('mux_prepare_lut')==0xb00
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
            name={1:'spy_mux_build_guard_retained_field',2:'spy_mux_try_warm_retained_field',
                  3:'spy_mux_warm_service_retained_field',4:'spy_mux_guard_plan',5:'spy_mux_warm_prime'}.get(method,
                'spy_sparse_retained_init' if kind==0 else 'spy_sparse_retained_update')
            stop(name)
            emu.commands(f'WRITE_REG R{r} {(r*37+method*13)&255}' for r in (*range(2,18),28,29))
            before=emu.command('READ_REGS');ret=int.from_bytes(emu.memory('SRAM',(before['sp']+1)&4095,2),'big')
            profiled=method==3 and not any(emu.memory('SPIRAM',0x1e640,960))
            if profiled:emu.commands(['PROFILE CLEAR','PROFILE ON'])
            emu.command(f'RUN_TO {ret}');emu.wait();after=emu.command('READ_REGS')
            if profiled:
                emu.command('PROFILE OFF')
                counts={n:emu.command(f'READ_PROFILE {syms[n]//2} 1')['samples'][0]['hits']
                    for n in ('SpiRamWriteU8','SpiRamWriteFrom')}
                assert counts==({'SpiRamWriteU8':0,'SpiRamWriteFrom':0} if after['regs'][20]==0
                    else {'SpiRamWriteU8':2,'SpiRamWriteFrom':4}),counts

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
            churn_seen={}
            steps=['noop','sprite-tile','sprite-x','sprite-flip','background','palette','restore']
            if base['name']=='captured-after-a':steps += ['churn-'+str(n) for n in range(24)]
            for step in steps:
                if step=='sprite-tile':cpu[0x201+record*4]^=1
                elif step=='sprite-x':cpu[0x203+record*4]=(cpu[0x203+record*4]+1)&255
                elif step=='sprite-flip':cpu[0x202+record*4]^=64
                elif step=='background':video[(cpu[0]&1)*1024]^=1
                elif step=='palette':video[2049]^=1
                elif step.startswith('churn-'):cpu[0x201+record*4]^=1
                elif step=='restore':cpu[:],video[:]=base['cpu'],base['video']
                current=field(cpu,video);source(cpu,video);assert invoke(1,cpu)[0][24]==0
                assert invoke(1,cpu,5)[0][24]==0
                cache_before=emu.memory('SRAM',0x400,1571)
                before=bytearray(emu.memory('SPIRAM',0,0x40000));old_used=int.from_bytes(old[56:58],'little')
                assert cache_before==before[0x18000+124:0x18000+1695]
                regs,clocks=invoke(1,cpu,3)
                assert regs[24]==0 and regs[22]|regs[23]<<8==23775,(base['name'],step,'status',regs[24])
                actual=emu.memory('SPIRAM',0x18000,23775);verify(actual,current)
                previous=prior[base['name'],step]
                assert h(ROOT/previous['plan_file'])==previous['plan_sha256']
                assert actual==(ROOT/previous['plan_file']).read_bytes(),(base['name'],step,'index changed plan bytes')
                external=emu.memory('SPIRAM',0,0x40000)
                dirty=external[0x1e640:0x1ea00]
                if regs[20]<2:
                    assert not any(dirty) and regs[21]==0
                    assert emu.memory('SRAM',0x400,1571)==cache_before,'warm service changed live AVR cache'
                    assert actual[124:]==old[124:] and actual[48:64]==old[48:64]
                    if regs[20]==0:
                        assert actual==old and external==before,'true no-op wrote SPI'
                    else:
                        for start,end in ((0x18005,0x18007),(0x18010,0x18030),(0x18040,0x1807c),(0x15924,0x15925)):
                            before[start:end]=external[start:end]
                else:
                    assert regs[20]==previous['mode']
                    if regs[20]==2:
                        assert old[55]==actual[55]==1
                        dirty=external[0x1e640:0x1ea00]
                        live=bytearray(48)
                        for y in range(240):
                            at=1695+y*92;ptr,mask=struct.unpack_from('<HI',actual,at)
                            off=ptr-0x400;length=mask.bit_count()*4
                            for unit in range(off//4,(off+length)//4):live[unit//8]|=1<<(unit%8)
                            if not any(dirty[y*4:y*4+4]):
                                assert actual[at:at+92]==old[at:at+92],(y,'unchanged record')
                                assert actual[124+off:124+off+length]==old[124+off:124+off+length],(y,'live old alias')
                        assert external[MAP:MAP_END]==live,'native occupancy differs from published live spans'
                        high=max((u+1)*4 for u in range(384) if live[u//8]>>(u%8)&1) if any(live) else 0
                        assert int.from_bytes(actual[56:58],'little')==high
                        if step.startswith('churn-'):
                            key=bytes(cpu[0x200:0x300])
                            if key in churn_seen:assert high<=churn_seen[key],'history still grows'
                            churn_seen[key]=high

                        for start,end in ((STAGE,END),(INDEX,INDEX_END),(MAP,MAP_END),(0x18000,0x18000+23775),(0x15924,0x15925)):
                            before[start:end]=external[start:end]
                    else:
                        assert regs[20]==3
                        for start,end in ((STAGE,END),(INDEX,INDEX_END),(MAP,MAP_END),(0x2e000,0x2e1e2),(0x15924,0x18000),(0x18000,0x18000+23775),(0x1dd00,0x1e623)):
                            before[start:end]=external[start:end]
                assert external==before,(base['name'],step,'SPI outside admitted arenas')
                archive=directory/'plans'/(base['name']+'--'+step+'.mux');write_if_changed(archive,actual)
                results.append(dict(name=base['name'],step=step,mode=regs[20],rows=regs[21],cycles=clocks,
                    baseline_cycles=previous['cycles'],baseline_plan_sha256=previous['plan_sha256'],
                    guarded=actual[55]==1,allocated_before=old_used,allocated_after=int.from_bytes(actual[56:58],'little'),
                    overwritten_cache_bytes=sum(a!=b for a,b in zip(old[124:124+old_used],actual[124:124+old_used])) if regs[20]==2 else 0,
                    plan_file=str(archive.relative_to(ROOT)),plan_sha256=h(archive)))
                old=actual
                print(f"PASS: native warm/indexed service {base['name']} {step}: mode{regs[20]}, {clocks} clocks",flush=True)
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    report=dict(passed=True,scope=__doc__,baseline_report_sha256=h(baseline_path),index_base=INDEX,index_end=INDEX_END,bitmap_base=MAP,bitmap_end=MAP_END,sources=hashes,bindings={str(p):v for p,v in bindings.items()},rom_sha256=rom_hash,
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),properties_sha256=h(info),
        source_cases=len(frames),cases=len(results),results=results,candidate_base=STAGE,candidate_end=END,unique_end=0x2e1e2,
        host_plans_supplied=False,host_dirty_masks_supplied=False,native_fg_append_implemented=True,
        cache_reclamation_implemented=True,new_row_deduplication_implemented=True,native_signature_index_implemented=True,native_idle_fast_path_implemented=True,warm_cache_preserved=True,warm_scratch_base=0xa23,warm_scratch_end=0xafb,no_op_writes_profiled=True,live_update_deadline_qualified=False,full_game_fit_qualified=False,gameplay_integrated=False)
    if args.case_index is not None:report.update(frame_index=args.case_index,total_frames=total_frames,guarded_independent_batch=True)
    write_if_changed(destination,json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'));p.add_argument('--limit',type=int)
    p.add_argument('--match');p.add_argument('--case-index',type=int);p.add_argument('--resume',action='store_true')
    main(p.parse_args())
