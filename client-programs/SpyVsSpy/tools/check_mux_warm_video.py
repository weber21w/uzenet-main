#!/usr/bin/env python3
"""Verify preserved warm cache, gated arming and native pixels with padding watched.

Native old-room init also builds its guarded cache plan; the retained update
then changes source data and the reclamation dispatcher updates that plan. Only
source CPU/PPU/ROM inputs are supplied. Scanout starts after preparation, so this
does not qualify live updates or game timing. A small captured-room tile change
explicitly exercises a reclaimed foreground payload, rather than cold fallback.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from audit_mux_plan import package
from build_mux_warm_video import build
from mux_guard_format import actual_plan
from check_fat import write_memory
from check_sparse import palette_lut
from check_sparse_pixel_kernel import expected
from direct_frame_format import to_sparse
from generate_sparse_scanline import WIDTHS
from mainloop_oracle import WorkEmulator
from mux_idle_video_inputs import corpus
from mux_shared_format import plan
from mux_unique_format import plan as unique_plan
from rom import ROOT,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory,elf,syms,deps=build(args)
    frames,bindings,rom_hash=corpus(args.reference)
    if args.match:frames=[r for r in frames if args.match in r['name']]
    if args.limit:frames=frames[:args.limit]
    assert frames
    originals={r['name']:r for r in corpus(args.reference)[0]}
    paths=('tools/check_mux_warm_video.py','tools/build_mux_warm_video.py','tools/mux_append_video_inputs.py','tools/mux_idle_video_inputs.py',
        'tools/mux_native_inputs.py','tools/mux_guard_format.py','tools/check_mux_append_retained.py','tools/check_sparse_frame.py',
        'tools/mux_unique_format.py','tools/generate_mux_unique_row.py','data/native/mux-unique/row.json',
        'tools/mux_shared_format.py','tools/mux_format.py','tools/audit_mux_plan.py',
        'tools/generate_mux_field_scanline.py','tools/generate_mux_scanline.py','tools/generate_packed_scanline.py',
        'tools/generate_repeat_scanline.py','tools/generate_sparse_scanline.py','tools/check_fat.py',
        'tools/check_sparse.py','tools/check_sparse_pixel_kernel.py','tools/direct_frame_format.py','tools/sparse_format.py',
        'tools/nes_colors.py','tools/title_assets.py','tools/mainloop_oracle.py','tools/emulator.py','tools/rom.py',
        'data/stream/nes-dac.bin','data/storage.inc','data/stream/config.inc','data/sparse/pair-encode.bin','data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths}
    dependencies={str(p):h(p) for p in deps}
    run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    a=lambda n:syms[n]&65535
    results=[];pixels=checkpoints=0
    for frame in frames:
        chosen=plan(frame['field'])
        if not chosen['admitted']:chosen=unique_plan(frame['field'])
        assert chosen['admitted']
        raw=to_sparse(frame['field'])
        gold=bytearray(package(frame['field'],chosen));gold[4]=2;gold[54]=int(chosen['refill_bytes']!=0)
        result=dict(name=frame['name'],source=frame['source'],source_sha256=frame['source_sha256'],
            immutable_foreground_cache=chosen['immutable_foreground_cache'],native_fields=0,
            unsupported_emphasis=bool(raw[6]&224),cache_resets_per_field=gold[54])
        with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
            def stop(label):
                emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
                assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
            stop('mux_field_ready')
            write_memory(emu,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
            lut_seed=bytes((i*53+19)&255 for i in range(1025))
            audio_seed=bytes((i*37+11)&255 for i in range(24))
            write_memory(emu,'SRAM',a('mux_lut'),lut_seed)
            write_memory(emu,'SRAM',a('spy_packed_audio'),audio_seed)
            stages=[]
            initial=originals[frame.get('initial_name','captured-after-a')]
            for stage,input_frame in ((0,initial),(1,frame),(2,frame)):
                if stage:stop('mux_field_run')
                write_memory(emu,'SPIRAM',0x10000,input_frame['cpu'])
                write_memory(emu,'SPIRAM',0x15000,input_frame['video'])
                write_memory(emu,'SRAM',a('mux_field_kind'),b'\1')
                write_memory(emu,'SRAM',a('mux_native_control'),input_frame['cpu'][:2]+b'\xd7')
                write_memory(emu,'SRAM',a('mux_retained_video_stage'),bytes([stage]))
                stop('spy_mux_retained_video_prepare')
                before=emu.command('READ_REGS')['cycle']
                stop('mux_field_done')
                assert emu.memory('SRAM',a('mux_native_status'),1)==b'\0',(frame['name'],stage)
                stages.append(emu.command('READ_REGS')['cycle']-before)
            result['native_init_update_plan_dispatch_cycles']=stages
            result['cold_prepare_dispatch_cycles']=stages[2]
            assert emu.memory('SRAM',a('spy_packed_audio'),24)==audio_seed
            assert emu.memory('SRAM',a('mux_lut'),1025)==lut_seed
            assert emu.memory('SRAM',a('mux_palette_bands'),256)==frame['cpu'][0x200:0x300]
            gold=emu.memory('SPIRAM',0x18000,23775)
            chosen=actual_plan(gold,frame['field'])
            result['cache_resets_per_field']=gold[54]
            result['immutable_foreground_cache']=chosen['immutable_foreground_cache']
            result['append_mode']=emu.memory('SRAM',a('mux_append_video_mode'),1)[0]
            result['guard_protocol']=gold[55]
            if frame['name']=='captured-room-sprite-tile':assert result['append_mode']==2 and gold[55]==1
            if 'expected_service_mode' in frame:
                assert result['append_mode']==frame['expected_service_mode']
                if 'classic-' in frame['name']:assert gold[54:56]==b'\1\0'
                if 'unique-' in frame['name']:assert gold[54:56]==b'\1\2'
            output=directory/'plans'/(frame['name']+'.mux');write_if_changed(output,bytes(gold))
            result.update(plan_file=str(output.relative_to(ROOT)),plan_sha256=h(output),
                initial_foreground_bytes=chosen['initial_foreground_bytes'],new_foreground_bytes=chosen['refill_bytes'])
            if result['unsupported_emphasis']:
                stop('mux_field_run');stop('mux_field_done')
                assert emu.memory('SRAM',a('mux_field_status'),1)==b'\1'
                assert emu.memory('SRAM',a('render_lines_count'),1)==b'\0'
                results.append(result);continue
            external=emu.memory('SPIRAM',0,0x40000)
            warm=result['append_mode']<2
            initial_resets=1 if warm else 2
            if warm:assert emu.memory('SRAM',a('mux_fg_cache'),1571)==chosen['initial']
            assert a('mux_fg_cache')+1571==0xa23 and a('mux_lut')==0xb00
            gap=emu.memory('SRAM',0xa23,221)
            emu.commands(['WATCH CLEAR ALL','WATCH SET 0 SRAM RW 2595 2815',
                          'PROFILE CLEAR','PROFILE ON'])
            stop('mux_field_armed')
            emu.command('PROFILE OFF')
            hits=emu.command(f'READ_PROFILE {syms["spy_mux_cache_reset"]//2} 1')['samples'][0]['hits']
            assert hits==int(not warm),'unexpected cache reload between service and arming'
            assert emu.memory('SRAM',a('mux_reset_calls'),1)==bytes([initial_resets])
            assert emu.memory('SRAM',0xa23,221)==gap
            result.update(warm_cache_preserved=warm,arming_cache_reloads=hits,
                native_initial_cache_loads=initial_resets,warm_scratch_base=0xa23,warm_scratch_end=0xafb)
            assert emu.memory('SRAM',a('mux_fg_cache'),1571)==chosen['initial']
            lut=palette_lut(raw[16:48],raw[6])
            assert emu.memory('SRAM',a('mux_lut'),1025)==lut
            expanded_palettes=bytes((a('mux_lut')>>8)+((gold[64+band*4+i//4]>>(i%4*2))&3)
                for band in range(15) for i in range(16))
            assert emu.memory('SRAM',a('mux_palette_bands'),240)==expanded_palettes
            emu.command('VIDEO_BEAM ENABLE')
            offsets=struct.unpack_from('<241H',raw,64)
            digest=sha256();first_clocks=[]
            for index in range(2):
                previous=None
                cache=bytearray(chosen['initial'])
                for y in range(240):
                    emu.command(f'RASTER_BREAK SET {y+9} 1776');emu.wait()
                    beam=emu.command('VIDEO_BEAM READ 0 1820')
                    if previous is None:first_clocks.append(beam['line_start_abs'])
                    else:assert beam['line_start_abs']-previous==1820
                    previous=beam['line_start_abs']
                    rgb=expected(raw[606+offsets[y]:606+offsets[y+1]],raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
                    expanded=bytes(v for x,v in enumerate(rgb) for _ in range(WIDTHS[x%8]))
                    assert bytes(beam['pixels'][299:1771])==expanded,(frame['name'],index,y,'Native-plan pixels')
                    assert beam['pixels'][1771:1776]==[0]*5
                    row=chosen['rows'][y];destination=row['write_offset'];refill=row['refill']
                    cache[destination:destination+len(refill)-1]=refill[:-1]
                    if y%16 in (0,15):
                        assert emu.memory('SRAM',a('mux_fg_cache'),1571)==cache,(frame['name'],index,y,'Native refill cache')
                        checkpoints+=1
                    cache[destination+len(refill)-1]=refill[-1]
                    pixels+=256;digest.update(rgb)
                emu.command('RASTER_BREAK CLEAR');stop('mux_field_cache_complete')
                assert emu.memory('SRAM',a('mux_fg_cache'),1571)==chosen['final_cache']==cache
                assert emu.memory('IO',0x22,1)[0]&16
                stop('spy_video_mux')
                assert emu.memory('SRAM',a('mux_reset_calls'),1)==bytes([initial_resets+(index+1)*gold[54]])
                assert emu.memory('SRAM',a('mux_reload_late'),1)==b'\0'
                assert emu.memory('SRAM',a('mux_fg_cache'),1571)==chosen['initial']
            assert first_clocks[1]-first_clocks[0]==476840
            assert emu.memory('SRAM',a('mux_lut'),1025)==lut
            assert emu.memory('SPIRAM',0,0x40000)==external
            assert not emu.memory('IO',0x4d,1)[0]&64
            assert emu.memory('SRAM',0xa23,221)==gap
            hit=emu.command('WATCH HIT')
            assert not hit.get('hit'),hit
            emu.command('WATCH CLEAR ALL')
            result.update(native_fields=2,rgb_sha256=digest.hexdigest(),line_clocks=1820,field_clocks=476840,
                host_row_updates=False,blanking_cache_reset_checked=True)
        results.append(result)
        print(f"PASS: guarded/reclaimed native plan and two fields, {frame['name']}, reset={gold[54]}",flush=True)
    assert hashes=={p:h(ROOT/p) for p in hashes} and all(h(p)==v for p,v in bindings.items())
    assert all(h(p)==v for p,v in dependencies.items())
    report=dict(passed=True,scope=__doc__,sources=hashes,dependencies=dependencies,bindings={str(p):v for p,v in bindings.items()},
        rom_sha256=rom_hash,fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),cases=len(results),results=results,
        native_fields=sum(r['native_fields'] for r in results),native_pixel_checks=pixels,cache_checkpoints=checkpoints,
        emphasis_rejections=sum(r['unsupported_emphasis'] for r in results),host_plans_supplied=False,
        native_streaming_fallback_implemented=True,native_retained_updates_feed_raster=True,native_fg_appends_feed_raster=True,host_packets_supplied=False,
        all_source_inputs_qualified=False,incremental_plan_allocation_implemented=True,cache_reclamation_implemented=True,native_signature_index_implemented=True,native_idle_fast_path_implemented=True,warm_idle_scratch_implemented=True,live_update_deadline_qualified=False,
        production_deadline_qualified=False,full_game_fit_qualified=False,physical_board_qualified=False,gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit or args.match else 'report.json'),json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','packrom','emulator'):p.add_argument('--'+name,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--reference',default=str(ROOT/'data/reference'))
    p.add_argument('--match');p.add_argument('--limit',type=int)
    main(p.parse_args())
