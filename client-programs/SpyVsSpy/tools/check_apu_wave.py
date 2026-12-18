#!/usr/bin/env python3
"""Verify source-clock timers and waveform endpoints against pinned Mesen.

Primary timer/channel methods run unchanged. Native endpoints include exact
triangle phase/DAC hold and multiple noise shifts per interval, with an exact
eight-shift shortcut. Effective controls stay constant during each advance.
This does not bind register/frame events, filter audio or schedule a raster.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import subprocess
import urllib.request
from check_apu_control import prepare as prepare_control
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed

NOISE_SHA='bf0c130295d7da226c069dfda6a8b95cf72c936419a93fb16e0be1db728ad685'
NAMES=('spy_wave_pulse','spy_wave_triangle','spy_wave_noise','spy_wave_pulse_refresh','spy_wave_timer')
PERIODS=(4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068)


def prepare(directory):
    prepare_control(directory)
    path=ROOT/'data/reference-apu-wave/sources/NoiseChannel.h'
    if not path.exists():
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes(urllib.request.urlopen('https://raw.githubusercontent.com/SourMesen/Mesen2/b9fa69ddc6d0a331fb103fdb5eef6904305703c2/Core/NES/APU/NoiseChannel.h').read())
    assert sha256(path.read_bytes()).hexdigest()==NOISE_SHA
    reference=directory/'reference-waves'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_wave_reference'),
        '-I',str(ROOT/'tests/apu_control_reference'),'-I',str(ROOT/'data/reference-apu-wave/sources'),
        '-I',str(ROOT/'data/reference-apu-control/sources'),'-I',str(ROOT/'data/reference-apu/sources'),
        '-I',str(directory/'include'),'-I',str(ROOT/'tests/apu_reference'),
        str(ROOT/'tests/apu_wave_reference/reference.cpp'),'-o',str(reference)],check=True)
    return reference


def packet(kind,timer=0,period=0,phase=0,dac=0,extra=0,delta=0,volume=15,control=0):
    return struct.pack('<BHHBBB HBB',kind,timer,period,phase,dac,extra,delta,volume,control)


def vectors():
    rng=random.Random(0x2a0357)
    for kind in range(5):yield f'api-{kind}',packet(kind,period=3,delta=17,volume=1,control=1)
    for mode in (0,1):
        for count in (7,8,9,16,65535):
            yield f'noise-prefix-{mode}-{count}',packet(2,phase=0x55,dac=0x6a,extra=15,delta=count,control=mode)
    for gate in (0,1):
        for phase in (0,15,16,31):
            yield f'triangle-prefix-{gate}-{phase}',packet(1,period=0,phase=phase,dac=5,delta=33,volume=gate)
    # Complete low-level timer reload domain at its first two expiry edges,
    # plus retained old timers after a period write and the $FFFF interval.
    for reload in range(65536):
        delta=min(65535,reload+1)
        yield f'timer-reload-{reload}',packet(4,timer=0,period=reload,delta=delta)
    for timer in (0,1,2,7,8,15,31,113,255,256,4095,32767,32768,65534,65535):
        for period in (0,1,2,3,7,8,255,256,2047,4095,32767,32768,65534,65535):
            for delta in sorted({0,1,timer,min(timer+1,65535),min(timer+2,65535),113,114,65535}):
                yield f'timer-edge-{timer}-{period}-{delta}',packet(4,timer=timer,period=period,delta=delta)
    # All states and both taps: one shift and the accelerated eight-shift path.
    for mode in range(2):
        for state in range(32768):
            for count in (1,8):
                yield f'noise-lfsr-{mode}-{state}-{count}',packet(2,phase=state&255,dac=state>>8,extra=state&15,delta=count,volume=(state>>4)&15,control=mode)
    # Cross chunk/tail boundaries and high-byte event counts; exercise actual
    # NTSC noise rates above the scanline sample rate without rate clipping.
    for mode in (0,1,255):
        for state in (0,1,2,0x41,0x4000,0x4211,0x7fff):
            for count in (0,1,2,7,8,9,15,16,17,31,32,63,127,255,256,257,1024,16384,65535):
                yield f'noise-count-{mode}-{state}-{count}',packet(2,phase=state&255,dac=state>>8,extra=13,delta=count,control=mode)
        for period in PERIODS:
            for timer in (0,1,period-1,4095):
                for delta in (0,1,113,114,255,65535):
                    state=rng.randrange(32768)
                    yield f'noise-period-{mode}-{period}-{timer}-{delta}',packet(2,timer,period-1,state&255,state>>8,7,delta,rng.randrange(16),mode)
    for kind in (0,1,3):
        for phase in range(32 if kind==1 else 8):
            for control in ((0,1,255) if kind==1 else range(4)):
                for period in (0,1,2,7,2047,4095,65535):
                    for delta in (0,1,2,7,8,31,32,33,113,114,65535):
                        volume=control if kind==1 else rng.randrange(16)
                        yield f'tonal-{kind}-{phase}-{control}-{period}-{delta}',packet(kind,0,period,phase,rng.randrange(16),0x69,delta,volume,control if kind!=1 else 0)
    for i in range(4096):
        kind=rng.randrange(5);state=rng.randrange(32768);phase=state&255 if kind==2 else rng.randrange(32 if kind==1 else 8)
        dac=state>>8 if kind==2 else rng.randrange(16)
        yield f'mixed-{i}',packet(kind,rng.randrange(65536),rng.randrange(65536),phase,dac,rng.randrange(16),rng.randrange(65536),rng.randrange(16),rng.randrange(2 if kind==2 else 4))


def main(args):
    directory=ROOT/'data/tests/apu-wave';directory.mkdir(parents=True,exist_ok=True)
    reference=prepare(directory);rows=list(vectors())
    if args.limit:rows=rows[:args.limit]
    raw=b''.join(p for _,p in rows)
    expected=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert len(raw)==len(rows)*12 and len(expected)==len(rows)*9
    sources=('src/apu_wave.S','tests/apu_wave_fixture.S')
    paths=(*sources,'src/apu_wave.h','src/source_abi.h','tools/check_apu_wave.py','tools/check_apu_control.py',
        'data/reference-apu-wave/sources.json',
        *(str(p.relative_to(ROOT)) for folder in ('tests/apu_wave_reference','tests/apu_control_reference','tests/apu_reference',
            'data/reference-apu-wave/sources','data/reference-apu-control/sources','data/reference-apu/sources',str((directory/'include').relative_to(ROOT)))
          for p in sorted((ROOT/folder).rglob('*')) if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-wave',sources)
    abi=set();measured={};timing={k:set() for k in range(5)};replays=0;output_hash=sha256()
    a=lambda name:symbols[name]&65535
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('main');guard=bytes((i*73+19)&255 for i in range(16))
        for name in ('wave_guard','wave_reset_guard'):write_memory(emu,'SRAM',a(name),guard)
        write_memory(emu,'SRAM',a('wave_reset_state'),bytes([255])*25)
        stop('spy_wave_reset');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
        for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],('Reset ABI',r)
        reset=bytearray(25);reset[20]=3;reset[22]=1
        assert emu.memory('SRAM',a('wave_reset_state'),25)==reset and after['regs'][1]==0
        abi.add('spy_wave_reset');measured['spy_wave_reset']=after['cycle']-before['cycle']
        stop('wave_ready')
        spi=emu.memory('IO',0x4e,1)+emu.memory('IO',0x4c,2)
        ports=emu.memory('IO',0x22,1)+emu.memory('IO',0x25,1)+emu.memory('IO',0x2b,1)+emu.memory('IO',0xb3,1)
        internal_start=a('__bss_end');assert internal_start<0xf00
        internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for start in range(0,len(rows),128):
            batch=rows[start:start+128];stop('wave_run')
            write_memory(emu,'SRAM',a('wave_count'),bytes([len(batch)]))
            write_memory(emu,'SRAM',a('wave_input'),b''.join(p for _,p in batch))
            tail=bytes((i*31+91)&255 for i in range(128*11));write_memory(emu,'SRAM',a('wave_output'),tail)
            if not start:
                for name in NAMES:
                    stop(name);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
                    assert after['regs'][1]==0;abi.add(name);measured[name]=after['cycle']-before['cycle']
            stop('wave_done');actual=emu.memory('SRAM',a('wave_output'),128*11)
            for i,(name,p) in enumerate(batch):
                record=actual[i*11:(i+1)*11];gold=expected[(start+i)*9:(start+i+1)*9]
                assert record[:9]==gold,(name,p.hex(),record.hex(),gold.hex())
                cycles=struct.unpack_from('<H',record,9)[0];timing[p[0]].add(cycles)
            assert actual[len(batch)*11:]==tail[len(batch)*11:]
            for name in ('wave_guard','wave_reset_guard'):assert emu.memory('SRAM',a(name),16)==guard
            stop('wave_run');write_memory(emu,'SRAM',a('wave_output'),tail)
            stop('wave_done');assert emu.memory('SRAM',a('wave_output'),128*11)==actual,('Waveform replay',start)
            assert emu.command('READ_REGS')['regs'][1]==0
            output_hash.update(actual[:len(batch)*11]);replays+=1
            if start%8192==0:print(f'PASS: clocked waveform {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal
        assert emu.memory('SRAM',a('wave_reset_state'),25)==reset
        assert emu.memory('IO',0x4e,1)+emu.memory('IO',0x4c,2)==spi
        assert emu.memory('IO',0x22,1)+emu.memory('IO',0x25,1)+emu.memory('IO',0x2b,1)+emu.memory('IO',0xb3,1)==ports
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,cases=len(rows),snapshot_replay_batches=replays,native_calls_including_replay=len(rows)*2,
        aggregate_wave_state_bytes=25,sources=hashes,saved_register_apis=sorted(abi),
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),
        selected_function_cycles=measured,timer_instrumentation_deltas_mod65536={str(k):sorted(v) for k,v in timing.items()},
        instrumented_delta_ranges_mod65536={str(k):[min(v),max(v)] for k,v in timing.items() if v},
        timing_scope='Selected function observations and 16-bit timer deltas; long advances can wrap. Not worst-case or raster deadline bounds.',
        input_stream_sha256=sha256(raw).hexdigest(),primary_endpoint_sha256=sha256(expected).hexdigest(),
        native_state_return_and_timing_sha256=output_hash.hexdigest(),noise_rate_clamped=False,triangle_phase_and_dac_hold_verified=True,
        cpu_clock_event_binding_implemented=False,transition_buffer_or_filter_implemented=False,
        production_source_work_clock_implemented=False,scheduled_audio_integrated=False,waveform_fidelity_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: source-clocked waveform endpoints {len(rows)} cases / {replays} replay batches',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
