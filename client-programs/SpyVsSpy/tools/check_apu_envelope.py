#!/usr/bin/env python3
"""Verify native pulse/noise envelope transitions against pinned original Mesen.

Tests the 3-byte state with externally supplied raw control, applied halt and
length. Source quarter-clock binding, sweep/triangle/noise frequency handling
and game waveform output remain separate integration work.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import subprocess
import urllib.request
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from prepare_apu_reference import COMMIT,prepare as prepare_counters
from rom import ROOT,write_if_changed

SHA='04e24352ad23351b9b673f2158c3de750fc97f72a07d081915680f5e8ecd2b9d'
NAMES=('spy_envelope_reset','spy_envelope_restart','spy_envelope_tick','spy_envelope_volume')


def prepare(directory):
    counters=prepare_counters();path=counters/'ApuEnvelope.h'
    url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/Core/NES/APU/ApuEnvelope.h'
    if not path.exists():path.write_bytes(urllib.request.urlopen(url).read())
    assert sha256(path.read_bytes()).hexdigest()==SHA
    include=directory/'include';copied=include/'NES/APU/ApuLengthCounter.h';write_if_changed(copied,(counters/'ApuLengthCounter.h').read_bytes())
    provenance=dict(mesen_commit=COMMIT,sources={'ApuEnvelope.h':dict(url=url,sha256=SHA),
        'ApuLengthCounter.h':dict(sha256=sha256(copied.read_bytes()).hexdigest()),
        'Mesen-LICENSE':dict(sha256=sha256((counters/'Mesen-LICENSE').read_bytes()).hexdigest())})
    write_if_changed(directory/'reference-sources.json',json.dumps(provenance,indent=2)+'\n')
    target=directory/'reference'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_reference'),'-I',str(counters),'-I',str(include),str(ROOT/'tests/apu_envelope_reference.cpp'),'-o',str(target)],check=True)
    return target,copied


def vectors():
    # Seven bytes: operation, start, signed divider byte, decay, control,
    # applied halt, length. The last two are owned by the existing length core.
    for kind in range(4):yield bytes([kind,0,0,3,0x0a,1,1])
    for start in range(2):
        for period in range(16):
            for divider in range(256):
                for decay in range(16):
                    for halt in range(2):
                        control=period|((decay&1)<<4)|((1-halt)<<5)|((divider&3)<<6)
                        yield bytes([2,start,divider,decay,control,halt,255 if divider&1 else 0])
    for control in range(256):
        for decay in range(16):
            for length in (0,1,255):yield bytes([3,control&1,(control+decay)&255,decay,control,(control>>5)&1,length])
    for kind in range(2):
        for value in range(256):yield bytes([kind,value&1,value,255-value,value,value&1,value])
    rng=random.Random(0x400c)
    for _ in range(8192):yield bytes([rng.randrange(4),rng.randrange(2),rng.randrange(256),rng.randrange(16),rng.randrange(256),rng.randrange(2),rng.choice((0,1,255))])


def main(args):
    directory=ROOT/'data/tests/apu-envelope';directory.mkdir(parents=True,exist_ok=True)
    reference,copied=prepare(directory)
    rows=list(vectors())
    if args.limit:rows=rows[:args.limit]
    raw=b''.join(rows);expected=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert len(expected)==len(rows)*4
    sources=('src/apu_envelope.S','tests/apu_envelope_fixture.S')
    paths=(*sources,'src/apu_envelope.h','tools/check_apu_envelope.py','tests/apu_envelope_reference.cpp',
        'data/reference-apu/sources/ApuEnvelope.h','data/reference-apu/sources/ApuLengthCounter.h',
        'data/reference-apu/sources/Mesen-LICENSE',str(copied.relative_to(ROOT)),
        *(str(p.relative_to(ROOT)) for p in (ROOT/'tests/apu_reference').rglob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-envelope',sources);abi=set();bench={};replays=0;operations=[0]*4
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        a=lambda name:symbols[name]&65535
        stop('main');guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',a('envelope_guard'),guard)
        internal_start=symbols['__bss_end']&65535;internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for start in range(0,len(rows),128):
            batch=rows[start:start+128];feed=b''.join(batch);tail=bytes((i*31+91)&255 for i in range(128*4))
            stop('envelope_run');write_memory(emu,'SRAM',a('envelope_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('envelope_input'),feed);write_memory(emu,'SRAM',a('envelope_output'),tail)
            if start==0:
                for symbol in NAMES:
                    stop(symbol);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    for r in (*range(1,18),*range(19,24),25,26,27,28,29):assert before['regs'][r]==after['regs'][r],(symbol,'ABI',r)
                    abi.add(symbol);bench[symbol]=after['cycle']-before['cycle']
            stop('envelope_done');actual=emu.memory('SRAM',a('envelope_output'),128*4);gold=expected[start*4:(start+len(batch))*4]
            assert actual[:len(gold)]==gold,('Envelope/reference',start,[(i,a,b) for i,(a,b) in enumerate(zip(actual,gold)) if a!=b][:12])
            assert actual[len(gold):]==tail[len(gold):]
            assert emu.memory('SRAM',a('envelope_guard'),16)==guard
            stop('envelope_run');write_memory(emu,'SRAM',a('envelope_output'),tail);stop('envelope_done')
            assert emu.memory('SRAM',a('envelope_output'),128*4)==actual,('Envelope snapshot replay',start)
            assert emu.command('READ_REGS')['regs'][1]==0
            replays+=1
            for row in batch:operations[row[0]]+=1
            if start%16384==0:print(f'PASS: envelope {start+len(batch)}/{len(rows)}',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal
        assert emu.memory('SRAM',a('envelope_guard'),16)==guard
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,cases=len(rows),native_operations_including_replay=len(rows)*2,snapshot_replay_batches=replays,
        operations=dict(zip(NAMES,operations)),envelope_state_bytes=3,three_voice_state_bytes=9,source_quarter_clock_bound=False,
        sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),
        input_stream_sha256=sha256(raw).hexdigest(),expected_stream_sha256=sha256(expected).hexdigest(),saved_register_apis=sorted(abi),
        selected_function_cycles=bench,primary_reference='Unmodified pinned Mesen ApuEnvelope.h',production_gameplay_integrated=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: envelopes {len(rows)} cases, {replays} replay batches; selected clocks {bench}',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
