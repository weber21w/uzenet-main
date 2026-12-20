#!/usr/bin/env python3
"""Full original NMI with source-clocked envelope/sweep/linear controls in AVR.

Reuses the existing original-6502 NMI/video/DMA oracle and immutable inputs.
The larger primary model computes hardware controls at their frame clocks.
Native source-work timing, waveform phase/output and active raster are unbound.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
from apu_tone_live import TonePrimary,compile_reference
from check_audio import SOURCES as BASE_SOURCES
from check_audio_bus import read_regions,write_regions
from check_fat import build,write_memory
from check_nmi import scenarios
from mainloop_oracle import WorkEmulator
from prepare_nmi_reference import prepare as prepare_nmi
from resident_fixture import prepare
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/tone-nmi';generated=prepare(directory);prepare_nmi()
    base=directory/'nmi_base_fixture.S';write_if_changed(base,(ROOT/'tests/ending_fixture.S').read_text())
    fixture=directory/'fixture.S';text=(ROOT/'tests/nmi_fixture.S').read_text()
    text='#include "'+str(ROOT/'src/apu_tone_bus.h')+'"\n'+text.replace('"../data/tests/nmi/nmi_base_fixture.S"','"'+str(base)+'"')
    assert text.count('spy_device_context: .skip SPY_DEVICE_BYTES')==1
    text=text.replace('spy_device_context: .skip SPY_DEVICE_BYTES','spy_device_context: .skip SPY_DEVICE_APU+SPY_TONE_BUS_BYTES')
    write_if_changed(fixture,text)
    executable=compile_reference(directory);rom=Rom.read(source_rom())
    sources=('src/nmi.S','src/source_devices.S','src/apu_tone_bus.S','src/apu_model.S','src/apu_envelope.S','src/apu_sweep.S','src/apu_triangle.S','src/resident_ppu.S',
        *('src/resident_state.S' if p=='src/source_data.S' else 'src/resident_oam.S' if p=='src/oam_publish.S' else p
          for p in BASE_SOURCES if p not in ('tests/audio_fixture.S','src/state_cache.S')),str(fixture.relative_to(ROOT)))
    flags=('-DSPY_BANKED_STATE=0','-DSPY_WRAP_GFX=1','-include','../src/resident_state_abi.h','-I',str(ROOT/'tests'),
        *(f'-Dspy_apu_bus_{name}=spy_tone_bus_{name}' for name in ('reset','sync','read','write')),
        '-Wl,-Tdata=0x800900,--wrap=spy_gfx_service_8f37,--wrap=SpiRamReadU8',
        '-Wl,'+','.join('--undefined='+s for s in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066','spy_device_reset','test_nmi_call')))
    kernel_source=str(Path(args.kernel).resolve()/'spiram.s')
    elf,symbols=build(args,'tone-nmi',(*sources,kernel_source),flags)
    paths=(*sources,'src/nmi.h','src/source_devices.h','src/apu_tone_bus.h','src/apu_model.h','src/apu_bus.h','src/apu_envelope.h','src/apu_sweep.h','src/apu_triangle.h',
        'src/source_abi.h','src/ppu_config.h','src/state_access.h','src/resident_state.h','src/resident_state_abi.h','src/storage_config.h','data/storage.inc','data/nmi-outline.bin',
        'tools/check_tone_nmi.py','tools/check_nmi.py','tools/check_audio_bus.py','tools/apu_tone_live.py','tools/check_apu_control.py','tools/resident_fixture.py','tools/check_ppu.py',
        'tests/nmi_fixture.S','tests/ending_fixture.S','tests/menu_call_fixture.S','tests/ending_io_fixture.S',*generated[:2],str(base.relative_to(ROOT)),
        'data/reference-scheduler/video.bin','data/reference-scheduler/report.json','data/reference-nmi/sources/NesCpu.cpp',
        *(str(p.relative_to(ROOT)) for folder in ('tests/apu_control_reference','tests/apu_reference','data/reference-apu-control/sources') for p in (ROOT/folder).rglob('*') if p.is_file()),
        'data/reference-apu/sources/ApuFrameCounter.h','data/reference-apu/sources/ApuLengthCounter.h','data/reference-apu/sources/ApuEnvelope.h',
        *(str(p.relative_to(ROOT)) for p in (directory/'include').rglob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    results=[];abi=set();seen_sreg=set();io_count=0;states=sha256();trace=sha256();cycles=[]
    with TonePrimary(executable) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        a=lambda name:symbols[name]&65535
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        guards=[]
        for start,end in ((len(payload),0x10000),(0x10800,0x15000),(0x15924,0x1b000),(0x1b200,0x20000)):
            value=bytes((i*73+(i>>9)+31)&255 for i in range(start,end));write_memory(emu,'SPIRAM',start,value);guards.append((start,value))
        internal_start=symbols['__bss_end']&65535;assert internal_start<0xf00
        internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for index,row in enumerate(scenarios(MPU,rom,primary)):
            if args.limit and index>=args.limit:break
            assert len(row['device'])==len(row['device_after'])==81
            events=len(row['feed'])//8;assert events<=64;feed=row['feed']+bytes([0x97])*(512-len(row['feed']))
            observed=[]
            for symbol in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066'):
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,bytes(v^0xa7 for v in row['before'])),('SPIRAM',0x15000,row['video']),('SPIRAM',0x1b000,feed),
                    ('SRAM',a('spy_device_context'),row['device']),('SRAM',a('spy_nmi_status'),b'\xff'),
                    ('SRAM',a('nmi_target'),struct.pack('<HI',symbols[symbol]//2,row['end'])+bytes([0,events])),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols['test_nmi_call']//2)+bytes(7))])
                stop('spy_state_load');emu.command('STEP_OUT');emu.wait();write_memory(emu,'SRAM',0x100,row['before'])
                stop(symbol)
                if symbol=='spy_nmi_interrupt_8066' and index<256:
                    emu.commands([f'WRITE_REG R{r} {(r*37+index)&255}' for r in range(32)]+[f'WRITE_MEM IO 95 {index}'])
                before=emu.command('READ_REGS')
                if symbol=='spy_nmi_interrupt_8066' and index<256:
                    assert before['sreg']==index and before['regs']==[(r*37+index)&255 for r in range(32)];seen_sreg.add(index)
                emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS');cycles.append(after['cycle']-before['cycle'])
                regs=range(32) if symbol=='spy_nmi_interrupt_8066' else (*range(2,18),28,29)
                for r in regs:assert before['regs'][r]==after['regs'][r],(row['name'],symbol,'ABI',r)
                if symbol=='spy_nmi_interrupt_8066':
                    assert before['sreg']==after['sreg'];emu.commands(['WRITE_REG R1 0','WRITE_REG R24 0','WRITE_MEM IO 95 0'])
                abi.add(symbol);stop('call_done')
                values,registers=read_regions(emu,[('SRAM',a('call_status'),1),('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),
                    ('SRAM',a('spy_device_context'),81),('SPIRAM',0x1b000,512),('SRAM',a('nmi_io_count'),1),('SRAM',a('spy_nmi_status'),1)])
                assert values[0]==b'\0',(row['name'],'Native status',list(values[0]))
                if symbol=='spy_nmi_interrupt_8066':assert values[6]==b'\0'
                actual=values[1];gold=row['after']
                assert actual[:0x160]+actual[0x200:]==gold[:0x160]+gold[0x200:],(row['name'],'RAM')
                assert values[2]==row['video_after'],(row['name'],'Video/OAM')
                assert values[3]==row['device_after'],(row['name'],'Full device/counter/control state',[(i,x,y) for i,(x,y) in enumerate(zip(values[3],row['device_after'])) if x!=y][:20])
                assert values[4]==feed and values[5]==bytes([events]) and registers['regs'][1]==0
                observed.append((actual,values[2],values[3]))
            assert observed[0]==observed[1],(row['name'],'Expanded-state NMI snapshot replay')
            io_count+=events;trace.update(row['feed']);states.update(row['before']+row['after']+row['video_after']+row['device_after'])
            results.append({k:row[k] for k in ('name','source_cycles','source_instructions','source_io_pcs','dma_stall')})
            if index%100==0:print(f"PASS: controlled full NMI {index+1} ({row['name']}, {events} requests)",flush=True)
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for start,value in guards:assert emu.memory('SPIRAM',start,len(value))==value
        assert emu.memory('SRAM',internal_start,len(internal))==internal
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    baseline=json.loads((ROOT/'data/tests/nmi/report.json').read_text())
    if not args.limit:assert trace.hexdigest()==baseline['bus_timestamp_feed_sha256'] and len(results)==baseline['calls']
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,calls=len(results),native_calls=len(results)*2,device_events=io_count,snapshot_replays=len(results),
        state_bytes=81,apu_counter_and_control_state_bytes=73,control_extension_bytes=21,sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(executable.read_bytes()).hexdigest(),kernel_spiram_sha256=sha256(Path(kernel_source).read_bytes()).hexdigest(),
        bus_timestamp_feed_sha256=trace.hexdigest(),state_and_output_sha256=states.hexdigest(),interrupt_sreg_values_tested=sorted(seen_sreg),native_entries_verified=sorted(abi),
        native_body_cycles_min=min(cycles),native_body_cycles_max=max(cycles),captured_ppu_inputs=sum(r['name'].startswith('captured-input/') for r in results),
        independent_whole_nmi_captures=0,cpu_stack_excluded='$0160..$01FF',quarter_half_clock_controls_bound=True,
        baseline_request_stream_preserved=not args.limit,baseline_report_sha256=sha256((ROOT/'data/tests/nmi/report.json').read_bytes()).hexdigest(),
        native_source_work_clock_implemented=False,active_raster_integrated=False,waveform_output_integrated=False,uzenet_rollback_implemented=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: full NMI with source-clocked controls, {len(results)} original calls / {len(results)*2} native calls / {io_count} requests',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');p.add_argument('--limit',type=int);main(p.parse_args())
