#!/usr/bin/env python3
"""Compare native NTSC vblank/NMI phase against pinned unchanged Mesen methods.

Non-phase rendering/mapper/audio/debug effects are inert reference callbacks.
This qualifies the phase component from seeded state, not hardware power-on
alignment, complete PPU behavior, all game work or live raster performance.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import subprocess
from prepare_source_phase import prepare
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def packet(dot=0,scan=241,frame=2,ctrl=128,mask=24,vbl=0,prev_render=1,render=1,dirty=0,
    line=0,prev_line=0,need=0,prev_need=0,alignment=3,ack=0,allow=1,status=0,cycles=2,op=0,value=0,time=0,prevent=0):
    state=struct.pack('<IHHI',time,dot,scan&65535,frame)+bytes([ctrl,mask,vbl,prevent,prev_render,render,dirty,line,prev_line,need,prev_need,alignment,ack,allow,status])
    assert len(state)==27
    return state+struct.pack('<HBBB',cycles,op,value,0)


def vectors():
    # Lead with both APIs, including a line rise in the last CPU cycle.
    yield packet(dot=0,scan=241,cycles=2)
    yield packet(need=1,prev_need=1,op=4,cycles=0)
    for alignment in range(4):
        for scan in (-1,0,239,240,241,260):
            for dot in (0,1,2,3,337,338,339,340):
                for op in range(5):
                    for value in ((0,128) if op==1 else (0,24) if op==2 else (0,)):
                        for phase in (0,1):
                            yield packet(dot=dot,scan=scan,frame=phase+1,ctrl=128,mask=24,
                                vbl=int(scan>=241),line=int(scan>=241),prev_line=int(scan>=241),
                                need=phase,prev_need=phase,alignment=alignment,cycles=2,op=op,value=value)
    # Complete dot domain around the status race and odd short prerender line.
    for scan in (-1,241):
        for dot in range(341):
            for alignment in range(4):
                for op in (0,1,2,3):
                    yield packet(dot=dot,scan=scan,frame=1,cycles=1,op=op,value=0,alignment=alignment)
    # Multiple complete fields, skipped-dot choices, frame/time wrap and gate.
    for cycles in (0,1,2,3,7,113,114,29780,29781,59561,65535):
        for mask in (0,8,16,24):
            for ctrl in (0,128):
                for alignment in range(4):
                    yield packet(dot=340,scan=-1,frame=0xffffffff,time=0xfffffff0,cycles=cycles,mask=mask,
                        render=bool(mask),prev_render=bool(mask),ctrl=ctrl,alignment=alignment)
    for op in (1,2):
        for allow in (0,1):
            for value in range(256):yield packet(op=op,value=value,allow=allow,cycles=1)
    for op in (0,1,2,3,5,255):
        for alignment in (0,3,4,255):yield packet(op=op,alignment=alignment,cycles=0)
    yield packet(op=4,need=1,prev_need=1,ack=1)
    rng=random.Random(0x2c028066)
    for i in range(1024):
        scan=rng.randrange(-1,261);mask=rng.randrange(256);vbl=int(scan>=241)
        ctrl=rng.randrange(256);line=int(bool(vbl and ctrl&128))
        yield packet(dot=rng.randrange(341),scan=scan,frame=rng.randrange(2**32),time=rng.randrange(2**32),
            ctrl=ctrl,mask=mask,vbl=vbl,line=line,prev_line=rng.randrange(2),need=rng.randrange(2),prev_need=rng.randrange(2),
            prev_render=rng.randrange(2),render=rng.randrange(2),dirty=1,alignment=rng.randrange(4),
            op=rng.randrange(5),cycles=rng.randrange(1,258),value=rng.randrange(256),allow=rng.randrange(2),prevent=rng.randrange(2))


def main(args):
    refdir=prepare();reference=refdir/'reference'
    subprocess.run(['g++','-std=c++17','-O2','-I',str(refdir),str(ROOT/'tests/source_phase_reference.cpp'),'-o',str(reference)],check=True)
    rows=list(vectors())
    for scan in (-1,0,120,239,240,241,260):
        for dot in (0,1,2,3,111,256,336,337,338,339,340):
            for n in (1,2,3,7,15,111,112,113,114,223,224,225,255,513,514,1000,29780,65535):
                rows.append(packet(scan=scan,dot=dot,frame=3,cycles=n,op=0))
    # Stable ordinary lines, including the frame increment at238->240 and
    # carry through all four frame/time bytes. Exercise every legal scanline.
    for scan in range(261):
        for dot in (0,1,111,338,339,340):
            for n in (1,112,113,223,224,225):
                rows.append(packet(scan=scan,dot=dot,frame=0xffffffff,time=0xfffffff0,cycles=n,op=0))
    expected=subprocess.run([str(reference)],input=b''.join(rows),stdout=subprocess.PIPE,check=True).stdout
    assert len(expected)==30*len(rows)
    paths=('src/source_phase.S','src/source_phase_lines.S','src/source_phase.h','src/source_abi.h','tests/source_phase_fixture.S',
        'tests/source_phase_reference.cpp','tools/check_source_phase.py','tools/check_source_phase_lines.py','tools/prepare_source_phase.py',
        'data/reference-source-phase/methods.inc','data/reference-source-phase/methods.json',
        *(str(p.relative_to(ROOT)) for p in (refdir/'sources').glob('*') if p.is_file()))
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'source-phase-lines',('src/source_phase_lines.S','tests/source_phase_fixture.S'))
    d=elf.parent;a=lambda n:symbols[n]&65535;digest=sha256();abi=set();replays=0
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('phase_ready');guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',a('phase_guard'),guard)
        end=a('__bss_end');assert end<0xf00
        tail=bytes((i*29+53)&255 for i in range(end,0x1000));write_memory(emu,'SRAM',end,tail)
        for start in range(0,len(rows),32):
            batch=rows[start:start+32];stop('phase_run');write_memory(emu,'SRAM',a('phase_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('phase_input'),b''.join(batch))
            if not start:
                for n in ('spy_source_phase_advance','spy_source_phase_accept'):
                    stop(n);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    for r in (*range(2,18),28,29,30,31):assert before['regs'][r]==after['regs'][r],(n,'ABI',r)
                    assert after['regs'][1]==0;abi.add(n)
            stop('phase_done');actual=emu.memory('SRAM',a('phase_output'),len(batch)*30);wanted=expected[start*30:(start+len(batch))*30]
            assert actual==wanted,(start,[(i,x,y) for i,(x,y) in enumerate(zip(actual,wanted)) if x!=y][:24],batch[next((i//30 for i,(x,y) in enumerate(zip(actual,wanted)) if x!=y),0)].hex())
            if not start:
                stop('phase_run');write_memory(emu,'SRAM',a('phase_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('phase_input'),b''.join(batch));stop('phase_done');assert emu.memory('SRAM',a('phase_output'),len(actual))==actual;replays+=len(batch)
            digest.update(actual)
            if start%2048==0:print('PASS: native phase cases',min(start+32,len(rows)),'/',len(rows),flush=True)
        assert emu.memory('SRAM',a('phase_guard'),16)==guard and emu.memory('SRAM',end,len(tail))==tail
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),sources=hashes,
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_sha256=sha256(reference.read_bytes()).hexdigest(),
        emulator_sha256=sha256(Path(args.emulator).read_bytes()).hexdigest(),cases=len(rows),snapshot_replays=replays,
        abi_checked=sorted(abi),output_sha256=digest.hexdigest(),context_bytes=27,ppu_alignment_cases=[0,1,2,3],
        source_power_on_sync_qualified=False,full_ppu_qualified=False,live_gameplay_integrated=False,physical_irq_qualified=False)
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n');print('PASS: native PPU/NMI phase',len(rows),'primary comparisons',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
