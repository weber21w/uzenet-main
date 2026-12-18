#!/usr/bin/env python3
"""Measure selected verified waveform calls, excluding active raster/scheduler.

Uses the existing built waveform fixture/reference without rebuilding either.
Debugger cycle counts remain full-width on long advances, unlike the fixture's
16-bit hardware timer. These selected observations are not deadline bounds.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_apu_wave import packet,NAMES,PERIODS
from check_fat import write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def vectors():
    for real in (8,15,127,1023,2047):
        for delta in (113,114):
            yield f'pulse-{real}-{delta}',packet(0,0,2*real+1,7,15,0x69,delta,15,1)
    for period in (0,1,2,31,127,2047):
        for gate in (0,1):
            yield f'triangle-{period}-gate-{gate}',packet(1,0,period,16,9,0x69,114,gate)
    for mode in (0,1):
        for period in PERIODS:
            for delta in (113,114):
                yield f'noise-{period}-mode-{mode}-{delta}',packet(2,0,period-1,0x11,0x42,7,delta,15,mode)
        yield f'noise-long-mode-{mode}',packet(2,0,3,0x11,0x42,7,65535,15,mode)
    yield 'pulse-refresh',packet(3,0,17,7,0,0x69,0,15,1)
    yield 'timer-long',packet(4,0,0,0,0,0,65535)


def main(args):
    directory=ROOT/'data/tests/apu-wave';elf=directory/'apu-wave.elf';reference=directory/'reference-waves'
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    hashes={str(p.relative_to(ROOT)):sha256(p.read_bytes()).hexdigest() for p in (elf,reference,ROOT/'src/apu_wave.S',ROOT/'src/apu_wave.h',ROOT/'tests/apu_wave_fixture.S',ROOT/'tools/check_apu_wave.py',Path(__file__))}
    rows=list(vectors());raw=b''.join(p for _,p in rows)
    expected=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout;assert len(expected)==9*len(rows)
    results=[];a=lambda name:symbols[name]&65535
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark-emulator') as emu:
        def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
        stop('wave_ready')
        for i,(name,p) in enumerate(rows):
            stop('wave_run');write_memory(emu,'SRAM',a('wave_count'),b'\1');write_memory(emu,'SRAM',a('wave_input'),p)
            entry=NAMES[p[0]];stop(entry);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),28,29):assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
            assert after['regs'][1]==0
            stop('wave_done');actual=emu.memory('SRAM',a('wave_output'),9)
            assert actual==expected[i*9:(i+1)*9],(name,'Primary endpoint',actual.hex(),expected[i*9:(i+1)*9].hex())
            results.append(dict(name=name,native_entry=entry,input=p.hex(),function_cycles=after['cycle']-before['cycle']))
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,selected_calls=len(rows),sources=hashes,results=results,
        includes_active_raster=False,includes_control_binding=False,includes_mix_or_filter=False,
        source_clock_event_binding_implemented=False,production_deadline_qualified=False)
    write_if_changed(directory/'benchmark.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: {len(rows)} selected waveform measurements, all endpoints match primary')
    for row in results:
        if row['name'] in ('pulse-8-114','pulse-127-114','triangle-0-gate-1','triangle-127-gate-1','noise-8-mode-0-114','noise-64-mode-0-114','noise-long-mode-1'):
            print(f"{row['name']}: {row['function_cycles']} cycles")


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
