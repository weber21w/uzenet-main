#!/usr/bin/env python3
"""Qualify the adapted four-voice stage against unchanged SMB3 AVR assembly.

This checks faithful reuse, not NES waveform fidelity or game/raster scheduling.
Upstream PCM is disabled. The new stage never accesses SPI or SYNC; the caller
owns output cadence and control conversion. Game playback remains unbound.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed

UPSTREAM_SHA='1cd11cec774bf711cf4d329516a412588640ab1b5947fa5f736a2bab17aec9c1'
FIELDS=('ApuPulse1PhaseLo','ApuPulse1PhaseHi','ApuPulse1StepLo','ApuPulse1StepHi','ApuPulse1Amp','ApuPulse1DutyLimit',
 'ApuPulse2PhaseLo','ApuPulse2PhaseHi','ApuPulse2StepLo','ApuPulse2StepHi','ApuPulse2Amp','ApuPulse2DutyLimit',
 'ApuTriPhaseLo','ApuTriPhaseHi','ApuTriStepLo','ApuTriStepHi','ApuTriAmp','ApuNoiseAmp','ApuNoiseLfsr',None,
 'ApuNoiseMode','ApuNoiseDivider8','ApuNoiseReload8','ApuLastSample')


def prepare(directory):
    source=ROOT/'data/reference-inline-mixer/smb3-2a03-inline.s'
    if not source.exists():
        sibling=ROOT.parents[2]/'uzebox-master/demos/SpiRamTiles/audio/2a03_inline.s'
        assert sibling.exists(),'The pinned sibling mixer source is required for this host-only oracle'
        write_if_changed(source,sibling.read_bytes())
    assert sha256(source.read_bytes()).hexdigest()==UPSTREAM_SHA,'Changed upstream mixer archive'
    include=directory/'include';include.mkdir(parents=True,exist_ok=True)
    write_if_changed(include/'defines.h','#pragma once\n#include <avr/io.h>\n#define SYNC_PORT PORTB\n#define SYNC_PIN PB0\n')
    aliases='/* Test-only aliases into the independent upstream context. */\n'
    for offset,name in enumerate(FIELDS):
        if name:aliases+=f'.global {name}\n.set {name},reference_state+{offset}\n'
    write_if_changed(directory/'reference_aliases.inc',aliases)
    return str(source.relative_to(ROOT)),str(include.relative_to(ROOT))


def vectors():
    rng=random.Random(0x2a0366)
    def state():
        s=bytearray(rng.randbytes(24));s[19]&=0x7f;s[20]=rng.randrange(2)
        return s
    # All 15-bit LFSR states, both feedback taps and both output gates; every
    # expiry uses divider 1. Other voices and controls vary independently.
    for mode in range(2):
        for lfsr in range(32768):
            s=state();struct.pack_into('<H',s,18,lfsr);s[20]=mode;s[21]=1
            yield f'noise-{mode}-{lfsr}',bytes(s)
    for divider in range(256):
        for mode in range(2):
            for reload in (0,1,2,255):
                s=state();s[20]=mode;s[21]=divider;s[22]=reload
                yield f'divider-{divider}-{mode}-{reload}',bytes(s)
    for phase in range(256):
        for duty in (0,1,32,64,128,192,224,255):
            for step in (0,1,255,256,65535):
                s=state();struct.pack_into('<HH',s,0,(phase<<8)|255,step)
                s[4]=15;s[5]=duty;struct.pack_into('<HH',s,6,(255-phase)<<8,step)
                s[10]=31;s[11]=255-duty
                yield f'pulses-{phase}-{duty}-{step}',bytes(s)
    for phase in range(256):
        for gate in (0,1,255):
            s=state();struct.pack_into('<HH',s,12,(phase<<8)|255,1);s[16]=gate
            yield f'triangle-{phase}-{gate}',bytes(s)
    for i in range(4096):yield f'mixed-{i}',bytes(state())


def main(args):
    directory=ROOT/'data/tests/apu-inline';directory.mkdir(parents=True,exist_ok=True)
    reference,include=prepare(directory)
    sources=('src/apu_inline.S','tests/apu_inline_fixture.S',reference)
    paths=(*sources,'src/apu_inline.h','tools/check_apu_inline.py',str((directory/'reference_aliases.inc').relative_to(ROOT)),include+'/defines.h')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-inline',sources,('-I',str(ROOT/include),'-Wl,--undefined=spy_inline_reset'))
    rows=list(vectors())
    if args.limit:rows=rows[:args.limit]
    results_hash=sha256();inputs_hash=sha256();timing={0:set(),1:set()};reference_timing=set();abi=set();body_cycles={};replays=0;sample_values=set()
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        def address(name):return symbols[name]&65535
        stop('main');guard=bytes((i*73+19)&255 for i in range(16))
        for name in ('inline_guard','reference_guard'):write_memory(emu,'SRAM',address(name),guard)
        write_memory(emu,'SRAM',address('inline_state'),bytes([255])*24)
        stop('spy_inline_reset');emu.commands([f'WRITE_REG R{r} {(r*29+17)&255}' for r in (*range(2,24),28,29)])
        before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
        for r in (*range(1,24),28,29):assert before['regs'][r]==after['regs'][r],('Reset ABI',r)
        reset=bytearray(24);reset[18]=reset[21]=reset[22]=1;reset[23]=128
        assert emu.memory('SRAM',address('inline_state'),24)==reset
        abi.add('spy_inline_reset');body_cycles['spy_inline_reset']=after['cycle']-before['cycle']
        stop('inline_ready')
        # Debugger IO region is AVR data space, including R0..R31 at $00..$1F.
        spi_baseline=emu.memory('IO',0x4e,1)+emu.memory('IO',0x4c,2)
        internal_start=symbols['__bss_end']&65535;assert internal_start<0x1000
        internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for start in range(0,len(rows),32):
            batch=rows[start:start+32];mode=(start//32)&1;symbol='spy_inline_output' if mode else 'spy_inline_sample'
            stop('inline_run');feed=b''.join(s for _,s in batch);tail=bytes((i*31+91)&255 for i in range(32*60))
            write_memory(emu,'SRAM',address('inline_count'),bytes([len(batch),mode]))
            write_memory(emu,'SRAM',address('inline_input'),feed)
            write_memory(emu,'SRAM',address('inline_output'),tail)
            if symbol not in abi:
                stop(symbol);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                for r in (*range(1,24),25,26,27,28,29):assert before['regs'][r]==after['regs'][r],(symbol,'ABI',r)
                body_cycles[symbol]=after['cycle']-before['cycle'];abi.add(symbol)
            if 'update_sound' not in abi:
                stop('update_sound');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                body_cycles['update_sound']=after['cycle']-before['cycle'];assert body_cycles['update_sound']==217
                abi.add('update_sound')
            stop('inline_done');actual=emu.memory('SRAM',address('inline_output'),32*60)
            for index,(name,seed) in enumerate(batch):
                record=actual[index*60:(index+1)*60];native=record[:24];original=record[24:48]
                assert native==original,(name,'Upstream waveform/state',native.hex(),original.hex())
                assert record[48]==native[23],(name,'Returned sample')
                assert record[49]==(seed[23] if mode else 0x67),(name,'PWM write/preservation')
                assert record[50:56]==bytes([0xa5,0xa4,0x5a])+spi_baseline,(name,'GPIO/SPI preservation',record[50:56].hex(),spi_baseline.hex())
                native_ticks,reference_ticks=struct.unpack_from('<HH',record,56)
                timing[mode].add(native_ticks);reference_timing.add(reference_ticks)
                assert native_ticks==body_cycles[symbol]+10,(name,'Native clocks',native_ticks,body_cycles[symbol])
                assert reference_ticks==body_cycles['update_sound']+8,(name,'Upstream clocks',reference_ticks)
                sample_values.add(record[48])
            assert actual[len(batch)*60:]==tail[len(batch)*60:],'Output guard'
            for name in ('inline_guard','reference_guard'):assert emu.memory('SRAM',address(name),16)==guard
            stop('inline_run');write_memory(emu,'SRAM',address('inline_output'),tail)
            stop('inline_done');assert emu.memory('SRAM',address('inline_output'),32*60)==actual,('Snapshot replay',start)
            assert emu.command('READ_REGS')['regs'][1]==0
            replays+=1;inputs_hash.update(feed);results_hash.update(actual[:len(batch)*60])
            if start%4096==0:print(f'PASS: reused inline mixer {start+len(batch)}/{len(rows)} ({batch[-1][0]})',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal,'Internal guard'
        for name in ('inline_guard','reference_guard'):assert emu.memory('SRAM',address(name),16)==guard
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,cases=len(rows),native_samples=len(rows)*2,upstream_samples=len(rows)*2,
        snapshot_replay_batches=replays,state_bytes=24,sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
        measured_function_cycles=body_cycles,native_timer_deltas={str(k):sorted(v) for k,v in timing.items()},
        reference_timer_deltas=sorted(reference_timing),sample_values=sorted(sample_values),saved_register_apis=sorted(abi),
        input_stream_sha256=inputs_hash.hexdigest(),state_sample_and_timing_sha256=results_hash.hexdigest(),
        reference='Unchanged archived SMB3/Zelda AVR update_sound, PCM disabled, original state addressed independently',
        spi_or_sync_touched_by_native_stage=False,production_mixer_selected=False,production_register_frontend_integrated=False,
        source_clock_or_raster_cadence_qualified=False,nes_waveform_fidelity_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: reused inline mixer {len(rows)} cases, {replays} replay batches; clocks {body_cycles}',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
