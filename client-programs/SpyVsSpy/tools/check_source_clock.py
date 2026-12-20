#!/usr/bin/env python3
"""Check native source-clock arithmetic, deadline service and snapshot replay.

Eligible CPU boundaries are explicit inputs. No PPU edge/NMI recognition,
whole-game work coverage or real-time raster qualification is implied.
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


def reference(raw):
    state=bytearray(raw[:12]);op=raw[12];arg=raw[13:17]
    mode,body,nxt,error=struct.unpack('<BHHB',raw[17:])
    events=bytearray(8)
    def now():return int.from_bytes(state[:4],'little')
    def put(t):state[:4]=(t&0xffffffff).to_bytes(4,'little')
    def arm(t):
        if not 0<(t-now())&0xffffffff<0x80000000:return 3
        state[4:8]=t.to_bytes(4,'little');state[8]=1;return 0
    def boundary():
        nonlocal mode
        while state[8] and not state[9] and (now()-int.from_bytes(state[4:8],'little'))&0xffffffff<0x80000000:
            state[8]=0;state[9]=1
            events[0]+=1;assert events[0]<=2
            events[1]=state[9];events[2:6]=state[:4];events[6:8]=state[10:12]
            if mode:
                mode=0;status=arm((now()+nxt)&0xffffffff)
                if status:state[9]=0;return status
            put(now()+body)
            assert state[9]==1 # Recursive boundary cannot dispatch another event.
            state[9]=0
            if error:return error
        return 0
    status=0
    if op==0:state[:4]=arg;state[4:]=bytes(8)
    elif op==1:status=arm(int.from_bytes(arg,'little'))
    elif op==2:put(now()+int.from_bytes(arg[:2],'little'))
    elif op==3:status=boundary()
    else:
        state[10:12]=arg[:2];put(now()+arg[2]);status=boundary()
    return bytes([status])+state+events


def vectors():
    rng=random.Random(0x90858066)
    def packet(now,deadline,armed,busy,op,arg,mode=0,body=0,nxt=1,error=0):
        return struct.pack('<IIBBH',now,deadline,armed,busy,rng.randrange(65536))+bytes([op])+arg+struct.pack('<BHHB',mode,body,nxt,error)
    for op in range(5):
        yield packet(1,1,int(op>=3),0,op,bytes([1,0,3,0]))
    for op in range(5):
        for now in (0,1,255,256,65535,65536,0x7fffffff,0x80000000,0xfffffffe,0xffffffff):
            for delta in (-1,0,1,2,255,256,65535,0x7fffffff,0x80000000):
                arg=((now+delta)&0xffffffff).to_bytes(4,'little') if op in (0,1) else struct.pack('<HH',delta&65535,0x9055)
                for armed,busy in ((0,0),(1,0),(1,1)):
                    yield packet(now,(now+1)&0xffffffff,armed,busy,op,arg,mode=1,body=17,nxt=1)
    for i in range(2048):
        now=rng.randrange(2**32);op=rng.randrange(5)
        yield packet(now,(now+rng.randrange(-20,21))&0xffffffff,rng.randrange(2),0,op,rng.randbytes(4),
            mode=rng.randrange(2),body=rng.randrange(65536),nxt=rng.randrange(1,65536),error=rng.choice((0,0,0,2,5)))


def main(args):
    d=ROOT/'data/tests/source-clock';d.mkdir(parents=True,exist_ok=True)
    rows=list(vectors());expected=[reference(r) for r in rows]
    sources=('src/source_clock.S','tests/source_clock_fixture.S')
    paths=(*sources,'src/source_clock.h','tools/check_source_clock.py','tools/check_fat.py','tools/emulator.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'source-clock',sources)
    abi=set();out_hash=sha256();a=lambda n:symbols[n]&65535
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),d/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {symbols[n]//2}');emu.wait()
        stop('clock_ready')
        guard=bytes((i*73+19)&255 for i in range(16));write_memory(emu,'SRAM',a('clock_guard'),guard)
        end=a('__bss_end');assert end<0xf00
        tail=bytes((i*29+53)&255 for i in range(end,0x1000));write_memory(emu,'SRAM',end,tail)
        for start in range(0,len(rows),64):
            batch=rows[start:start+64];stop('clock_run')
            write_memory(emu,'SRAM',a('clock_count'),bytes([len(batch)]))
            write_memory(emu,'SRAM',a('clock_input'),b''.join(batch))
            if not start:
                for n in ('spy_source_clock_reset','spy_source_clock_arm','spy_source_clock_advance','spy_source_clock_boundary','spy_source_clock_work'):
                    stop(n);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                    for reg in (*range(2,18),28,29,30,31):assert before['regs'][reg]==after['regs'][reg],(n,reg)
                    assert after['regs'][1]==0;abi.add(n)
            stop('clock_done')
            actual=emu.memory('SRAM',a('clock_output'),len(batch)*21)
            wanted=b''.join(expected[start:start+len(batch)])
            assert actual==wanted,(start,[(i,x,y) for i,(x,y) in enumerate(zip(actual,wanted)) if x!=y][:16])
            if start==0:
                stop('clock_run');write_memory(emu,'SRAM',a('clock_count'),bytes([len(batch)]));write_memory(emu,'SRAM',a('clock_input'),b''.join(batch));stop('clock_done')
                assert emu.memory('SRAM',a('clock_output'),len(actual))==actual
            out_hash.update(actual)
        assert emu.memory('SRAM',a('clock_guard'),16)==guard
        assert emu.memory('SRAM',end,len(tail))==tail
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    report=dict(passed=True,scope=__doc__,cases=len(rows),snapshot_replays=64,context_bytes=12,
        sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(args.emulator).read_bytes()).hexdigest(),
        input_sha256=sha256(b''.join(rows)).hexdigest(),output_sha256=out_hash.hexdigest(),abi_checked=sorted(abi),
        source_frame_phase_qualified=False,whole_game_work_covered=False,physical_irq_qualified=False)
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n');print(f'PASS: source clock {len(rows)} cases, wrap/deadlines/nonrecursive service and replay',flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
