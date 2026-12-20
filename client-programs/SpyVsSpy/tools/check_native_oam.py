#!/usr/bin/env python3
"""Compare guarded native $917A iterations with the original35 instructions.

Exercise quiet-budget boundaries, pointer page penalties/wrap, ROM/RAM domains,
terminal sentinels, carry/coordinate wrap and complete fallback preservation.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import sys
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def main(a):
    if a.py65_path:sys.path.insert(0,a.py65_path)
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());rng=random.Random(0x917a)
    sources=('tests/native_oam_fixture.S','src/native_oam_routine.S',str(Path(a.kernel).resolve()/'spiram.s'))
    elf,sy=build(a,'native-oam',sources,('-I../src','-I'+str(Path(a.kernel).resolve())))
    inputs={str(p):sha256((ROOT/p).read_bytes()).hexdigest() for p in (*sources,'tools/check_native_oam.py','src/source_abi.h','src/timed_world.h','data/storage.inc','data/SpyVsSpy.dat')}
    vectors=[]
    pointers=[0x8000,0x80fc,0x80fd,0x80fe,0x80ff,0x8ffe,0xfffb,0xfffc,0xfffd,0xffff,0x1234,0x7fff]
    pointers+=[0x8000+rng.randrange(32765) for _ in range(24)]
    sentinel=next(0x8000+i for i in range(32765) if rom.prg[i]==0x80);pointers.append(sentinel)
    for ptr in pointers:
        for budget in (0,107,108,109,224):
            for actor in (0,1,63,64,255):vectors.append((ptr,budget,actor,0,0))
    vectors+=[(0x8000,224,0,1,0),(0x8000,224,0,0,1)]
    results=[];taken=0;crosses=set()
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(n):emu.command(f'RUN_TO {sy[n]//2}');emu.wait();return emu.command('READ_REGS')
        stop('native_ready');payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();write_memory(emu,'SPIRAM',0,payload)
        for index,(ptr,budget,actor,nmi,prepaid) in enumerate(vectors):
            state=bytearray(rng.randbytes(2048));state[0x7b]=actor;state[0x7f:0x81]=ptr.to_bytes(2,'little')
            initial=[rng.randrange(256) for _ in range(16)];initial[3]=rng.randrange(2);initial[9]=prepaid;initial[11]=rng.randrange(32);initial[12:14]=[0,6];initial[14]=budget
            stop('native_ready');write_memory(emu,'SPIRAM',0x10000,state);write_memory(emu,'SRAM',0x600,state[:256]);write_memory(emu,'SRAM',(sy['spy_timed_nmi_context']&65535)+2,bytes([nmi]))
            emu.commands(f'WRITE_REG R{i+2} {value}' for i,value in enumerate(initial));before=emu.command('READ_REGS');stop('native_done');after=emu.command('READ_REGS')
            expected_take=budget>=108 and not nmi and not prepaid and actor<64 and 0x8000<=ptr<=0xfffc and rom.prg[ptr-0x8000]!=0x80
            assert after['regs'][24]==int(expected_take),(index,'admission')
            actual=bytearray(emu.memory('SPIRAM',0x10000,2048));actual[:256]=emu.memory('SRAM',0x600,256)
            if expected_take:
                memory=list(state)+[0]*(0x8000-2048)+list(rom.prg);cpu=MPU(memory=memory,pc=0x917a);cpu.a,cpu.x,cpu.y=initial[:3];cpu.p=0x20|initial[3]
                for _ in range(35):cpu.step()
                assert cpu.pc==0x917a
                assert actual==bytes(memory[:2048]),(index,'RAM')
                nz=after['regs'][6]
                assert tuple(after['regs'][2:6])==(cpu.a,cpu.x,cpu.y,cpu.p&1),(index,'registers',after['regs'][2:6],(cpu.a,cpu.x,cpu.y,cpu.p&1))
                assert (nz==0,bool(nz&128))==(bool(cpu.p&2),bool(cpu.p&128)),(index,'NZ')
                assert after['regs'][13]==(initial[11]+cpu.processorCycles)&255 and after['regs'][16]==budget-cpu.processorCycles,(index,'clocks')
                assert all(after['regs'][r]==before['regs'][r] for r in (*range(7,13),14,15,17,28,29)),(index,'preservation')
                taken+=1;crosses.add(cpu.processorCycles-105)
            else:
                assert actual==state,(index,'fallback RAM')
                assert after['regs'][2:18]==initial,(index,'fallback registers')
            results.append(dict(index=index,taken=expected_take,cycles=after['cycle']-before['cycle']))
        assert emu.memory('SPIRAM',0,len(payload))==payload,'ROM cache mutation'
    assert taken and crosses=={0,1,2,3},crosses
    for p,h in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
    write_if_changed(elf.parent/'report.json',json.dumps(dict(passed=True,sources=inputs,rom_sha256=rom.digest,elf_sha256=sha256(elf.read_bytes()).hexdigest(),emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),cases=len(results),taken=taken,page_penalties=sorted(crosses),results=results,source_timing_integration=False),indent=2)+'\n')
    print('PASS:',len(results),'native routine cases;',taken,'admitted; all indexed-page penalties')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');main(p.parse_args())
