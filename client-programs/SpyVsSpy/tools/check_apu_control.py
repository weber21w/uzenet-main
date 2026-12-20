#!/usr/bin/env python3
"""Verify native pulse sweep and triangle linear control with original Mesen.

The unchanged primary channel classes execute register/clock operations. This
checks control state and the sequencer gate, not DDS/analog waveform fidelity,
source-clock callback binding or game/raster/network integration.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import subprocess
import urllib.request
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from prepare_apu_reference import COMMIT,prepare as prepare_counters
from rom import ROOT,write_if_changed

FILES={
 'SquareChannel.h':'9c463397a80f3eca003a942696646172bb167114c0d318ee0905d31ae9820b46',
 'TriangleChannel.h':'ac57fcd352a7189bc6b13edb3d59e24d85c5502067094e306d333e70315e7b3b',
 'NesApu.cpp':'d8d3982ddd9792766b9c2bb37e3b7329a5a0522d04693dc2dd781ab6f2cff8ad',
 'ApuTimer.h':'21ee0c3072bc48fa89f177d46ad23d6b20af610e43948a9f0f1d79bfc7c556b5'}
NAMES=('spy_sweep_reset','spy_sweep_control','spy_sweep_timer_low','spy_sweep_timer_high','spy_sweep_tick','spy_sweep_probe',
       'spy_triangle_reset','spy_triangle_restart','spy_triangle_tick','spy_triangle_gate')
KINDS=(*range(6),*range(16,20))


def prepare(directory):
    primary=ROOT/'data/reference-apu-control/sources';primary.mkdir(parents=True,exist_ok=True)
    provenance={}
    for name,digest in FILES.items():
        path=primary/name;url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/Core/NES/APU/{name}'
        if not path.exists():path.write_bytes(urllib.request.urlopen(url).read())
        assert sha256(path.read_bytes()).hexdigest()==digest,(name,'Changed primary source')
        provenance[name]=dict(url=url,sha256=digest)
    counters=prepare_counters();envelope=counters/'ApuEnvelope.h'
    if not envelope.exists():envelope.write_bytes(urllib.request.urlopen(f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/Core/NES/APU/ApuEnvelope.h').read())
    assert sha256(envelope.read_bytes()).hexdigest()=='04e24352ad23351b9b673f2158c3de750fc97f72a07d081915680f5e8ecd2b9d'
    include=directory/'include';copied=[]
    for path in (envelope,counters/'ApuLengthCounter.h',primary/'ApuTimer.h'):
        target=include/'NES/APU'/path.name;write_if_changed(target,path.read_bytes());copied.append(str(target.relative_to(ROOT)))
    write_if_changed(primary/'Mesen-LICENSE',(counters/'Mesen-LICENSE').read_bytes())
    write_if_changed(primary.parent/'sources.json',json.dumps(dict(mesen_commit=COMMIT,sources=provenance),indent=2)+'\n')
    reference=directory/'reference'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(ROOT/'tests/apu_control_reference'),'-I',str(primary),'-I',str(include),'-I',str(ROOT/'tests/apu_reference'),
                    str(ROOT/'tests/apu_control_reference/reference.cpp'),'-o',str(reference)],check=True)
    return reference,copied


def packet(kind,period=0,divider=0,reload=0,decoded=0,control=0,first=0,value=0):
    return struct.pack('<BHBBBBBB',kind,period,divider,reload,decoded,control,first,value)


def vectors():
    for kind in KINDS:
        if kind<16:yield packet(kind,0x432,1,1,3,0xd2,1,0x27)
        else:yield bytes([kind,0x43,1,0x37,0x55,0x67,0xa3,1,0x2f])
    for period in range(2048):
        for shift in range(8):
            for negate in range(2):
                for first in range(2):
                    raw=0x80|(((period+shift)&7)<<4)|(negate<<3)|shift
                    yield packet(5,period,1,0,((raw>>4)&7)+1,raw,first)
                    yield packet(4,period,1,0,((raw>>4)&7)+1,raw,first)
                    yield packet(4,period,1,0,((raw>>4)&7)+1,raw&127,first)
    edges=(0,7,8,0x3ff,0x400,0x7fe,0x7ff)
    for divider in range(256):
        for first in range(2):
            for reload in range(2):
                for decoded in range(9):
                    for raw in (0,8,0x80,0x88,0x81,0xd2,0xd3,0xee,0xff):
                        yield packet(4,edges[(divider+raw)%len(edges)],divider,reload,decoded,raw,first)
    for kind in (0,1):
        for raw in range(256):
            for first in range(2):yield packet(kind,edges[raw%len(edges)],raw,raw&1,raw%9,raw,first,raw)
    for high in range(8):
        for previous_low in (0,255):
            for value in range(256):
                for first in range(2):yield packet(2,high<<8|previous_low,value,first,value%9,(value+high)&255,first,value)
    for low in range(256):
        for value in range(256):
            for first in range(2):yield packet(3,((low&7)<<8)|low,value,first,value%9,(low+value)&255,first,value)
    # Linear counter reload/control is immediate; length-halt timing remains
    # separately owned by the native length core and is not approximated here.
    for counter in range(256):
        for reload in range(2):
            for raw in range(256):yield bytes([18,counter,reload,0x37,0x55,0x67,raw,1,0])
    for counter in range(256):
        for reload in range(2):
            for length in (0,1,255):
                for raw in (0,0x7f,0x80,0xff):yield bytes([19,counter,reload,0x37,0x55,0x67,raw,length,0])
    for kind in (16,17):
        for value in range(256):yield bytes([kind,value,value&1,0x37,0x55,0x67,value,value,value])
    rng=random.Random(0x4005)
    for _ in range(4096):
        kind=rng.choice(KINDS)
        if kind<16:yield packet(kind,rng.randrange(2048),rng.randrange(256),rng.randrange(2),rng.randrange(9),rng.randrange(256),rng.randrange(2),rng.randrange(256))
        else:yield bytes([kind,rng.randrange(256),rng.randrange(2),0x37,0x55,0x67,rng.randrange(256),rng.randrange(256),rng.randrange(256)])


def main(args):
    directory=ROOT/'data/tests/apu-control';directory.mkdir(parents=True,exist_ok=True)
    reference,copied=prepare(directory);rows=list(vectors())
    if args.limit:rows=rows[:args.limit]
    raw=b''.join(rows);expected=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert len(expected)==len(rows)*10
    sources=('src/apu_sweep.S','src/apu_triangle.S','tests/apu_control_fixture.S')
    paths=(*sources,'src/apu_sweep.h','src/apu_triangle.h','tools/check_apu_control.py',*copied,
           'data/reference-apu-control/sources.json',*(str(p.relative_to(ROOT)) for p in (ROOT/'data/reference-apu-control/sources').glob('*') if p.is_file()),
           *(str(p.relative_to(ROOT)) for base in ('tests/apu_control_reference','tests/apu_reference') for p in (ROOT/base).rglob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'apu-control',sources);abi=set();bench={};replays=0;operations={k:0 for k in KINDS}
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        a=lambda name:symbols[name]&65535
        stop('main');guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',a('control_guard'),guard)
        internal_start=symbols['__bss_end']&65535;internal=bytes((i*29+53)&255 for i in range(internal_start,0x1000));write_memory(emu,'SRAM',internal_start,internal)
        for start in range(0,len(rows),128):
            batch=rows[start:start+128];tail=bytes((i*31+91)&255 for i in range(128*10))
            stop('control_run');write_memory(emu,'SRAM',a('control_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('control_input'),b''.join(batch));write_memory(emu,'SRAM',a('control_output'),tail)
            if start==0:
                for symbol in NAMES:
                    stop(symbol);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    for r in (*range(1,18),28,29):assert before['regs'][r]==after['regs'][r],(symbol,'ABI',r)
                    abi.add(symbol);bench[symbol]=after['cycle']-before['cycle']
            stop('control_done');actual=emu.memory('SRAM',a('control_output'),128*10);gold=expected[start*10:(start+len(batch))*10]
            if actual[:len(gold)]!=gold:
                diff=[(i,a,b) for i,(a,b) in enumerate(zip(actual,gold)) if a!=b];index=diff[0][0]//10
                raise AssertionError(('Control/reference',start+index,batch[index].hex(),actual[index*10:(index+1)*10].hex(),gold[index*10:(index+1)*10].hex(),diff[:12]))
            assert actual[len(gold):]==tail[len(gold):] and emu.memory('SRAM',a('control_guard'),16)==guard
            stop('control_run');write_memory(emu,'SRAM',a('control_output'),tail);stop('control_done')
            assert emu.memory('SRAM',a('control_output'),128*10)==actual,('Control snapshot replay',start)
            assert emu.command('READ_REGS')['regs'][1]==0
            replays+=1
            for row in batch:operations[row[0]]+=1
            if start%16384==0:print(f'PASS: pulse/triangle control {start+len(batch)}/{len(rows)}',flush=True)
        assert emu.memory('SRAM',internal_start,len(internal))==internal
        assert emu.memory('SRAM',a('control_guard'),16)==guard
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,cases=len(rows),native_operations_including_replay=len(rows)*2,snapshot_replay_batches=replays,
        operations={NAMES[KINDS.index(k)]:v for k,v in operations.items()},sweep_state_bytes_per_pulse=5,triangle_linear_state_bytes=2,
        sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(reference.read_bytes()).hexdigest(),
        input_stream_sha256=sha256(raw).hexdigest(),expected_stream_sha256=sha256(expected).hexdigest(),saved_register_apis=sorted(abi),selected_function_cycles=bench,
        primary_reference='Unmodified pinned Mesen SquareChannel.h/TriangleChannel.h/ApuTimer.h with test-only transport/config plumbing',
        quarter_half_clock_bound=False,production_gameplay_integrated=False,waveform_fidelity_qualified=False)
    write_if_changed(directory/('quick-report.json' if args.limit else 'report.json'),json.dumps(report,indent=2)+'\n')
    print(f'PASS: pulse/triangle controls {len(rows)} cases, {replays} replay batches; selected clocks {bench}',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--limit',type=int);main(p.parse_args())
