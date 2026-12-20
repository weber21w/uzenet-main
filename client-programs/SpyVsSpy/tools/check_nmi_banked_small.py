#!/usr/bin/env python3
"""Original full NMI versus cached-PRG banked AVR source RAM/video/OAM and APU counters.

The original ROM executes on the host. Its bus timestamps feed a test-only
provider; the native device adapter computes status without supplied read
results. This proves call semantics and replay at an explicit boundary, not
production NMI placement, physical raster deadlines or waveform output.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys
from apu_live import Primary,compile_reference
from check_audio import SOURCES as BASE_SOURCES
from check_audio_bus import original as audio_original,read_regions,write_regions
from build_small import build
from frozen_nmi_small import frozen_build
from check_fat import write_memory
from check_ppu import PRIORITY,VideoMemory,cases as video_cases
from mainloop_oracle import WorkEmulator
from nmi_devices_oracle import run as check_devices
from check_nmi import scenarios
from prepare_nmi_reference import COMMIT as PIN,DMA_SHA,DMA_SOURCE,prepare as prepare_nmi
from generate_banked_devices import generate
from rom import ROOT,Rom,source_rom,write_if_changed

def main(args):
    assert args.start >= 0 and (args.stop is None or args.stop > args.start)
    assert not args.limit or args.start == 0 and args.stop is None
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/nmi-banked-small';directory.mkdir(parents=True,exist_ok=True)
    if args.resume and (args.start or args.stop is not None):
        candidates=list((directory/'parts').glob(f'{args.start:04d}-*.json'))
        for path in candidates:
            cached=json.loads(path.read_text())
            valid=(cached.get('passed') and cached.get('range_start')==args.start and
                (cached.get('range_end')==args.stop if args.stop is not None else cached.get('reference_exhausted')) and
                cached.get('memory_guards_checked') and cached.get('source_hashes_checked') and
                cached.get('emulator_sha256')==sha256(Path(args.emulator).read_bytes()).hexdigest() and
                cached.get('rom_sha256')==sha256(source_rom().read_bytes()).hexdigest())
            if valid:
                valid=all((ROOT/p).is_file() and sha256((ROOT/p).read_bytes()).hexdigest()==v for p,v in cached['sources'].items())
            if valid:
                valid=all(p.is_file() and sha256(p.read_bytes()).hexdigest()==v for p,v in (
                    (directory/'nmi-banked-small.elf',cached['fixture_elf_sha256']),
                    (directory/'reference-live',cached['reference_executable_sha256']),
                    (ROOT/cached['state_feed_file'],cached['state_feed_sha256']),
                    (ROOT/cached['bus_feed_file'],cached['bus_feed_sha256'])))
            if valid:
                print(f"PASS: reused guarded NMI batch {cached['range_start']}..{cached['range_end']-1}",flush=True)
                return
    dispatch=generate();generated=(str(dispatch.relative_to(ROOT)),'data/native/banked-devices/dispatch.json')
    write_if_changed(directory/'nmi_base_fixture.S',(ROOT/'tests/ending_fixture.S').read_text())
    fixture=directory/'fixture.S'
    text=(ROOT/'tests/nmi_fixture.S').read_text().replace('../data/tests/nmi/nmi_base_fixture.S',str(directory/'nmi_base_fixture.S'))
    text+='\n.section .bss\n.global spy_banked_dma_buffer\nspy_banked_dma_buffer: .skip 16\n'
    write_if_changed(fixture,text)
    prepare_nmi()
    executable=compile_reference(directory);rom=Rom.read(source_rom())
    sources=('src/nmi_banked.S',str(dispatch.relative_to(ROOT)),'src/banked_dma.S','src/banked_ppu.S',
        'src/apu_bus.S','src/apu_model.S','src/compact_source_abi.S',*(p for p in BASE_SOURCES if p!='tests/audio_fixture.S'),
        str(fixture.relative_to(ROOT)))
    extra=('-include','../src/compact_source_abi.h','-DSPY_BANKED_STATE=1','-DSPY_WRAP_GFX=1','-I../src','-I../tests',
        '-Wl,-Tdata=0x800900,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8',
        '-Wl,'+','.join('--undefined='+s for s in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066','spy_nmi_dma_92fe','spy_device_reset','test_nmi_call','test_device_call')))
    builder=frozen_build if args.reuse_build else build
    elf,symbols=builder(args,'nmi-banked-small',(*sources,str(Path(args.kernel).resolve()/'spiram.s')),extra)
    paths=(*sources,'src/nmi.h','src/compact_source_abi.h','src/nmi.S','src/banked_devices.h','src/source_devices.S','src/source_devices.h','tools/generate_banked_devices.py','src/apu_bus.h','src/apu_model.h','src/source_abi.h',
        'src/ppu_config.h','src/state_access.h','src/resident_state.h','src/resident_state_abi.h','src/storage_config.h',
        'data/storage.inc','data/nmi-outline.bin','tools/check_nmi_banked_small.py','tools/merge_nmi_small_parts.py','tools/check_nmi.py','tools/nmi_devices_oracle.py','tools/prepare_nmi_reference.py','tools/check_audio_bus.py','tools/apu_live.py',
        'tools/rom.py','tools/emulator.py','tools/mainloop_oracle.py','tools/check_fat.py',str(Path(sys.modules[MPU.__module__].__file__).resolve()),
        'tools/check_ppu.py','tests/ending_fixture.S','tests/menu_call_fixture.S','tests/ending_io_fixture.S',
        *generated[:2],str((directory/'nmi_base_fixture.S').relative_to(ROOT)),DMA_SOURCE,str(fixture.relative_to(ROOT)),
        'data/reference-nmi/sources.json','data/reference-nmi/sources/Mesen-LICENSE',
        'data/reference-scheduler/video.bin','data/reference-scheduler/report.json',
        'data/reference-apu/sources.json','data/reference-apu/sources/ApuFrameCounter.h','data/reference-apu/sources/ApuLengthCounter.h',
        'tests/apu_bus_live.cpp',*(str(p.relative_to(ROOT)) for p in (ROOT/'tests/apu_reference').rglob('*') if p.is_file()))
    paths=(*paths,'src/compact_native_helpers.S','src/compact_source_abi.S','src/compact_source_abi.h',
        'tools/native_outline.py','tools/build_outlined.py','tools/generate_compact_native.py',
        'tools/build_lookup.py','tools/build_short.py','tools/build_late.py','tools/build_small.py','tools/native_outline_small.py','tools/verify_native_outline_small.py','tools/native_outline_late.py','tools/verify_native_outline_late.py','tools/native_short_branches.py','tools/generate_rom_lookup_sources.py','src/rom_lookups.S','src/rom_lookups.h','tools/native_hot_state.py','tools/native_edits.py','tools/hot_source_selection.py','tools/native_outline_extended.py',
        str((directory/'base-build.json').relative_to(ROOT)),str((directory/'branches/manifest.json').relative_to(ROOT)),str((directory/'short-build.json').relative_to(ROOT)),str((directory/'late/manifest.json').relative_to(ROOT)),str((directory/'late-build.json').relative_to(ROOT)),str((directory/'small/manifest.json').relative_to(ROOT)),str((directory/'build.json').relative_to(ROOT)),str((directory/'outlined/manifest.json').relative_to(ROOT)),
        str((directory/'hot/manifest.json').relative_to(ROOT)),str((directory/'lookups/manifest.json').relative_to(ROOT)),
        *(str(p.relative_to(ROOT)) for p in sorted((directory/'native').glob('*')) if p.suffix in ('.S','.json')))
    if args.reuse_build:paths=(*paths,'tools/frozen_nmi_small.py',str((directory/'frozen/manifest.json').relative_to(ROOT)))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    results=[];abi=set();statuses=set();dma_stalls=set();state_hash=sha256();trace_hash=sha256();io_count=0;cycles=[];seen_sreg=set()
    state_feed=bytearray();trace_feed=bytearray();completed_end=args.start
    with Primary(executable) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(symbol):emu.command(f"RUN_TO {symbols[symbol]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready')
        # IO debugger addresses include the register file: SREG is $5F.
        # These CLI fixtures have no physical timer ISR; exercise I as data.
        emu.command('WRITE_MEM IO 110 0 0 0')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        guards=[]
        for begin,end in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000),(0x1b200,0x20000)):
            guard=bytes((i*73+(i>>9)+31)&255 for i in range(begin,end));write_memory(emu,'SPIRAM',begin,guard);guards.append((begin,guard))
        internal_start=symbols['__bss_end']&65535
        assert internal_start<symbols['spy_oam'] and symbols['spy_line_admission']==0xe34
        internal=[]
        for begin,end in ((internal_start,0xd1c),(0xe1c,0xe34),(0xed4,0x1000)):
            guard=bytes((i*29+53)&255 for i in range(begin,end))
            write_memory(emu,'SRAM',begin,guard);internal.append((begin,guard))
        for index,row in enumerate(scenarios(MPU,rom,primary)):
            if args.limit and index>=args.limit:break
            if args.stop is not None and index>=args.stop:break
            # Regenerate the original reference prefix, preserving its exact
            # primary command stream, but execute only this native batch.
            if index<args.start:continue
            events=len(row['feed'])//8;assert events<=64
            feed=row['feed']+bytes([0x97])*(512-len(row['feed']))
            # Hot ranges are poisoned only AFTER native load, to catch stale
            # PPU reads. Cold OAM stays canonical; no full resident copy exists.
            snapshot=row['before']
            def prepare_call(symbol):
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,snapshot),
                    ('SPIRAM',0x15000,row['video']),('SPIRAM',0x1b000,feed),
                    ('SRAM',symbols['spy_device_context']&65535,row['device']),
                    ('SRAM',symbols['spy_nmi_status']&65535,b'\xff'),
                    ('SRAM',symbols['nmi_target']&65535,struct.pack('<HI',symbols[symbol]//2,row['end'])+bytes([0,events])),
                    ('SRAM',symbols['call_target']&65535,struct.pack('<H',symbols['test_nmi_call']//2)+bytes(7))])
                stop('spy_state_load');emu.command('STEP_OUT');emu.wait()
                for begin,end in ((0,256),(0x400,0x480),(0x7a0,0x7c0)):
                    write_memory(emu,'SPIRAM',0x10000+begin,bytes(v^0xa7 for v in row['before'][begin:end]))
            def observe(symbol):
                stop('call_done')
                vals,registers=read_regions(emu,[('SRAM',symbols['call_status']&65535,1),('SPIRAM',0x10000,2048),
                    ('SPIRAM',0x15000,2340),('SRAM',symbols['spy_device_context']&65535,60),
                    ('SPIRAM',0x1b000,512),('SRAM',symbols['nmi_io_count']&65535,1),('SRAM',symbols['spy_nmi_status']&65535,1)])
                assert vals[0]==b'\0',(row['name'],'Native status',list(vals[0]))
                if symbol=='spy_nmi_interrupt_8066':assert vals[6]==b'\0',(row['name'],'Interrupt status',list(vals[6]))
                actual=vals[1];expected=row['after']
                assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(row['name'],'RAM',[(hex(i),a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b and not 0x160<=i<0x200][:16])
                assert vals[2]==row['video_after'],(row['name'],'Video/OAM',[(hex(i),a,b) for i,(a,b) in enumerate(zip(vals[2],row['video_after'])) if a!=b][:16])
                assert vals[3]==row['device_after'],(row['name'],'Device/APU',[(i,a,b) for i,(a,b) in enumerate(zip(vals[3],row['device_after'])) if a!=b][:16])
                assert vals[4]==feed and vals[5]==bytes([events]),(row['name'],'Feed/order')
                assert registers['regs'][1]==0
                return actual,vals[2],vals[3]
            observed=[]
            for symbol in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066'):
                prepare_call(symbol)
                stop(symbol);before=emu.command('READ_REGS');start_cycle=before['cycle']
                if symbol=='spy_nmi_interrupt_8066' and index<256:
                    emu.commands([f'WRITE_REG R{r} {(r*37+index)&255}' for r in range(32)]+[f'WRITE_MEM IO 95 {index}'])
                    before=emu.command('READ_REGS')
                    assert before['sreg']==index,('SREG input not set',index,before['sreg'])
                    assert before['regs']==[(r*37+index)&255 for r in range(32)]
                    seen_sreg.add(before['sreg'])
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                check=range(32) if symbol=='spy_nmi_interrupt_8066' else (*range(2,18),28,29)
                for r in check:assert before['regs'][r]==after['regs'][r],(symbol,'ABI',r,before['regs'][r],after['regs'][r])
                if symbol=='spy_nmi_interrupt_8066':
                    assert before['sreg']==after['sreg'],('Interrupt SREG',before['sreg'],after['sreg'])
                    emu.commands(['WRITE_REG R1 0','WRITE_REG R24 0','WRITE_MEM IO 95 0'])
                abi.add(symbol)
                cycles.append(after['cycle']-start_cycle)
                observed.append(observe(symbol))
            assert observed[0]==observed[1],(row['name'],'Context-preserving replay')
            statuses.update(row['statuses']);dma_stalls.add(row['dma_stall']);io_count+=events
            checked_state=row['before']+row['after']+row['video_after']+row['device_after']
            state_hash.update(checked_state);trace_hash.update(row['feed'])
            state_feed.extend(checked_state);trace_feed.extend(row['feed']);completed_end=index+1
            results.append({k:row[k] for k in ('name','source_cycles','source_instructions','source_io_pcs','dma_stall')})
            if index%100==0:print(f"PASS: banked NMI {index+1} ({row['name']}, {events} boundaries)",flush=True)
        device_apis=check_devices(emu,symbols,primary,rom) if args.stop is None else None
        if device_apis:print(f"PASS: source device APIs {device_apis['cases']} cases, {device_apis['snapshot_replays']} replays",flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for begin,guard in guards:assert emu.memory('SPIRAM',begin,len(guard))==guard,('External guard',hex(begin))
        for begin,guard in internal:assert emu.memory('SRAM',begin,len(guard))==guard,('Internal guard',hex(begin))
        primary_stream_hash=sha256(b''.join(primary.events)).hexdigest()
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    assert results and (args.stop is None or completed_end==args.stop)
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,emulator_sha256=sha256(Path(args.emulator).read_bytes()).hexdigest(),calls=len(results),native_calls=len(results)*2,
        device_events=io_count,snapshot_replays=len(results),native_entries_verified=sorted(abi),
        computed_status_values=sorted(statuses),dma_stall_clocks=sorted(dma_stalls),sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(executable.read_bytes()).hexdigest(),
        state_and_output_sha256=state_hash.hexdigest(),bus_timestamp_feed_sha256=trace_hash.hexdigest(),
        primary_command_stream_sha256=primary_stream_hash,native_body_cycles_min=min(cycles),native_body_cycles_max=max(cycles),
        device_context_bytes=60,dma_scratch_bytes=16,live_source_hot_bytes=416,oam_bytes=256,hot_spi_poisoned=True,compact_source_abi_selected=True,native_outlining_selected=True,device_apis=device_apis,cpu_stack_excluded='$0160..$01FF',
        interrupt_sreg_values_tested=sorted(seen_sreg),
        dma_timing_reference={'url':f'https://github.com/SourMesen/Mesen2/blob/{PIN}/Core/NES/NesCpu.cpp','sha256':DMA_SHA,
            'scope':'Analytically derived no-DMC halt/alignment/transfer rule in the pinned CycleCount convention; not independent DMA hardware capture.'},
        captured_inputs=sum(r['name'].startswith('captured-input/') for r in results),independent_whole_nmi_captures=0,
        production_source_clock_integrated=False,production_raster_integrated=False,waveform_output_implemented=False,
        full_game_rollback_implemented=False,results=results)
    if args.start or args.stop is not None:
        stem=f'{args.start:04d}-{completed_end:04d}'
        state_path=directory/'parts'/(stem+'-states.bin');trace_path=directory/'parts'/(stem+'-bus.bin')
        write_if_changed(state_path,state_feed);write_if_changed(trace_path,trace_feed)
        report.update(range_start=args.start,range_end=completed_end,reference_exhausted=args.stop is None,
            state_feed_file=str(state_path.relative_to(ROOT)),state_feed_sha256=sha256(state_feed).hexdigest(),
            bus_feed_file=str(trace_path.relative_to(ROOT)),bus_feed_sha256=sha256(trace_feed).hexdigest(),
            memory_guards_checked=True,source_hashes_checked=True,independent_native_batch=True)
        destination=directory/'parts'/(stem+'.json')
    else:destination=directory/('quick-report.json' if args.limit else 'report.json')
    write_if_changed(destination,json.dumps(report,indent=2)+'\n')
    print(f'PASS: banked NMI {len(results)} original calls, {len(results)*2} native calls, {io_count} boundaries',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--limit',type=int);p.add_argument('--start',type=int,default=0);p.add_argument('--stop',type=int);p.add_argument('--resume',action='store_true');p.add_argument('--reuse-build',action='store_true');main(p.parse_args())
