#!/usr/bin/env python3
"""Compare combined source-clocked counters/envelopes/sweeps/linear state.

Actual pinned Mesen channel classes and frame/length code provide outcomes.
Source CPU timestamps are supplied; waveform timers/output, native work-clock
accounting, raster and gameplay networking are not integrated by this test.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from apu_tone_live import TonePrimary,compile_reference
from check_apu_bus import groups as counter_groups,packet,core
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed

NAMES=('spy_tone_bus_reset','spy_tone_bus_write','spy_tone_bus_read','spy_tone_bus_sync')


def control_groups():
    rows=[]
    def add(name,kind,address=0,value=0,time=0,reference=None):
        rows.append((name,packet(kind,address,value,time),reference))
    def reset(name):add(name+'/reset',0,reference=core(0))
    # A control write immediately before a frame edge must retain the old
    # applied halt until after the envelope tick on that same source clock.
    for mode in (0,0x80):
        for control in (0x00,0x0f,0x10,0x1f,0x20,0x2a,0x30,0x3f,0x8f,0xc4):
            for phase in (7457,14913,22371,37281 if mode else 29829):
                edge=phase+3 # The CPU-even $4017 write applies after three clocks.
                reset(f'control-{mode}-{control}-{edge}')
                add('enable',1,0x4015,15,reference=core(1,0x4015,15))
                for address,value in ((0x4000,control),(0x4004,control),(0x400c,control),(0x4008,0xff),
                    (0x4002,0xff),(0x4003,0x0f),(0x4006,0xff),(0x4007,0x0f),(0x400b,0x08),(0x400f,0x08)):
                    add('init',1,address,value,reference=core(1,address,value))
                add('frame',1,0x4017,mode,reference=core(1,0x4017,mode))
                before=edge-1;add('to-edge',3,time=before,reference=core(3,cycles=before))
                for address in (0x4000,0x4004,0x400c):add('toggle-halt',1,address,control^32,before,core(1,address,control^32))
                add('edge',3,time=edge,reference=core(3,cycles=1))
                add('after-edge',3,time=edge+1,reference=core(3,cycles=1))
                add('long-control',3,time=edge+60000,reference=core(3,cycles=59999))
                add('status',2,0x4015,0,edge+60000,core(2))
    # At quarter 17 a period-zero envelope has decayed to zero. Toggling
    # loop/halt immediately before that edge distinguishes the old applied
    # halt from the new raw register bit; a raw-bit shortcut fails this case.
    for address in (0x4000,0x4004,0x400c):
        for control in (0,32):
            reset('envelope-loop-race')
            add('enable',1,0x4015,15,reference=core(1,0x4015,15))
            add('envelope-control',1,address,control,reference=core(1,address,control))
            add('envelope-restart',1,address+3,8,reference=core(1,address+3,8))
            edge=3+4*29830+7457;now=0
            while now<edge-1:
                step=min(25000,edge-1-now);now+=step
                add('envelope-decay',3,time=now,reference=core(3,cycles=step))
            add('envelope-toggle-at-edge',1,address,control^32,now,core(1,address,control^32))
            add('envelope-edge',3,time=edge,reference=core(3,cycles=1))
            add('envelope-commit',3,time=edge+1,reference=core(3,cycles=1))
            add('envelope-next-quarter',3,time=edge+7456,reference=core(3,cycles=7455))
    # Enabled sweeps, reloads, zero shifts, overflow, and subsequent CPU timer
    # writes across both pulse channels. Sweep never rewrites CPU mirrors.
    for first in range(2):
        base=0x4000 if first else 0x4004
        for raw in (0,8,0x80,0x88,0x81,0x87,0xd2,0xd3,0xee,0xff):
            for period in (0,7,8,0x3ff,0x400,0x7fe,0x7ff):
                reset('sweep');add('enable',1,0x4015,15,reference=core(1,0x4015,15))
                for address,value in ((base,0x8f),(base+2,period&255),(base+3,(period>>8)|8),(base+1,raw)):
                    add('write',1,address,value,reference=core(1,address,value))
                for frame in range(10):
                    now=(frame+1)*30000;add('sweep-frame',3,time=now,reference=core(3,cycles=30000))
                    if frame==4:add('overwrite-low',1,base+2,0x37,now,core(1,base+2,0x37))
                    if frame==7:add('overwrite-high',1,base+3,0x08,now,core(1,base+3,0x08))
    # Linear reload/control changes, disabled length, and writes during both
    # four- and five-step mode without any invented frame-count release gate.
    for raw in (0,1,0x7f,0x80,0x81,0xff):
        reset('triangle');add('enable',1,0x4015,4,reference=core(1,0x4015,4))
        add('linear-control',1,0x4008,raw,reference=core(1,0x4008,raw))
        add('linear-restart',1,0x400b,8,reference=core(1,0x400b,8))
        for step in range(64):
            now=(step+1)*7457;add('linear-step',3,time=now,reference=core(3,cycles=7457))
            if step%7==0:add('linear-control',1,0x4008,raw^128,now,core(1,0x4008,raw^128))
            if step%11==0:add('linear-restart',1,0x400b,8,now,core(1,0x400b,8))
    return rows


def main(args):
    directory=ROOT/'data/tests/apu-tone-bus';directory.mkdir(parents=True,exist_ok=True)
    reference=compile_reference(directory)
    fixture=directory/'fixture.S'
    original=(ROOT/'tests/apu_bus_fixture.S').read_text()
    text=original.replace('"../src/apu_bus.h"','"'+str(ROOT/'src/apu_tone_bus.h')+'"').replace('SPY_APU_BUS_BYTES','SPY_TONE_BUS_BYTES').replace('spy_apu_bus_','spy_tone_bus_')
    write_if_changed(fixture,text)
    sources=('src/apu_tone_bus.S','src/apu_model.S','src/apu_envelope.S','src/apu_sweep.S','src/apu_triangle.S',str(fixture.relative_to(ROOT)))
    paths=(*sources,'src/apu_tone_bus.h','src/apu_bus.h','src/apu_model.h','src/apu_envelope.h','src/apu_sweep.h','src/apu_triangle.h','src/source_abi.h',
        'tools/check_apu_tone_bus.py','tools/apu_tone_live.py','tools/check_apu_control.py','tools/check_apu_bus.py','tools/apu_model_vectors.py','tests/apu_bus_fixture.S',
        *(str(p.relative_to(ROOT)) for base in ('tests/apu_control_reference','tests/apu_reference','data/reference-apu-control/sources') for p in (ROOT/base).rglob('*') if p.is_file()),
        'data/reference-apu/sources/ApuFrameCounter.h','data/reference-apu/sources/ApuEnvelope.h','data/reference-apu/sources/ApuLengthCounter.h',
        *(str(p.relative_to(ROOT)) for p in (directory/'include').rglob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-tone-bus',sources)
    scenarios=counter_groups();scenarios[0][1].extend(control_groups())
    if args.limit:scenarios=[(None,scenarios[0][1][:args.limit])]
    results=[];abi=set();replays=errors=0;records=[];primary_stream=sha256()
    with TonePrimary(reference) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        a=lambda name:symbols[name]&65535
        stop('call_ready');guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',a('bus_guard'),guard)
        internal_start=symbols['__bss_end']&65535;internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        state=bytes(73)
        for origin,rows in scenarios:
            if origin is not None:
                primary.reset();primary.time=origin;state=primary.state();write_memory(emu,'SRAM',a('bus_state'),state)
            expected=[]
            for name,p,c in rows:
                before=state;kind,address,value,time=struct.unpack('<BHBI',p)
                if c is not None:
                    reference_kind,reference_address,reference_value,cycles=struct.unpack('<BHBH',c)
                    output=primary.command(reference_kind,reference_address,reference_value,cycles)
                    if reference_kind==0:primary.time=0
                    elif reference_kind==3:primary.time=time
                    state=primary.state()
                    expected.append(output[:4]+state)
                else:
                    unsupported=(kind==2 and address!=0x4015) or (kind==1 and (address not in (*range(0x4000,0x4014),0x4015,0x4017) or address==0x4015 and value&16))
                    expected.append(bytes([2 if unsupported else 3,0,0,0])+state);errors+=1
                records.append(before+p+expected[-1])
            for start in range(0,len(rows),32):
                batch=rows[start:start+32]
                if results:stop('call_run')
                snapshot=emu.memory('SRAM',a('bus_state'),73)
                write_memory(emu,'SRAM',a('command_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('command_buffer'),b''.join(p for _,p,_ in batch))
                tail=bytes((i*29+67)&255 for i in range(32*77));write_memory(emu,'SRAM',a('output_buffer'),tail)
                if not results:
                    for name in NAMES:
                        stop(name);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                        for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
                        assert after['regs'][1]==0;abi.add(name)
                stop('call_done');actual=emu.memory('SRAM',a('output_buffer'),32*77)
                for i,(name,p,_) in enumerate(batch):
                    current=actual[i*77:(i+1)*77];gold=expected[start+i]
                    assert current==gold,(name,'Tone bus',p.hex(),[(j,x,y) for j,(x,y) in enumerate(zip(current,gold)) if x!=y][:20])
                assert actual[len(batch)*77:]==tail[len(batch)*77:]
                assert emu.memory('SRAM',a('bus_guard'),16)==guard
                stop('call_run');write_memory(emu,'SRAM',a('bus_state'),snapshot);write_memory(emu,'SRAM',a('output_buffer'),tail)
                stop('call_done');assert emu.memory('SRAM',a('output_buffer'),32*77)==actual,('Tone snapshot replay',start)
                assert emu.memory('SRAM',a('bus_guard'),16)==guard
                assert emu.command('READ_REGS')['regs'][1]==0
                replays+=1;results.extend(name for name,_,_ in batch)
                if start%1024==0:print(f'PASS: tone bus {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal
        primary_stream.update(b''.join(primary.events))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    archive=b''.join(records);write_if_changed(directory/('quick-records.bin' if args.limit else 'records.bin'),archive)
    report=dict(passed=True,scope=__doc__,operations=len(results),snapshot_replay_batches=replays,additional_atomic_error_checks=errors,state_bytes=73,
        control_state_bytes=21,record_bytes=158,sources=hashes,abi_entries=sorted(abi),fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),
        primary_stream_sha256=primary_stream.hexdigest(),record_archive_sha256=sha256(archive).hexdigest(),source_frame_clock_controls_bound=True,
        native_source_work_clock_implemented=False,waveform_output_integrated=False,production_gameplay_integrated=False,results=results)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: combined tone bus {len(results)} operations, {replays} replay batches',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
