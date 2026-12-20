#!/usr/bin/env python3
"""Check controlled-NMI partial effects and context preservation on I/O failure.

Starts active original music, then stops original execution before each device
request in turn. This verifies documented error prefixes, not a claim that NES
hardware produces these test transport failures. Uses the built tone-NMI ELF.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from apu_tone_live import TonePrimary
from check_audio_bus import original as audio_original,read_regions,write_regions
from check_nmi import original
from check_nmi_faults import Fault,FaultBus
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/tone-nmi';elf=directory/'tone-nmi.elf';exe=directory/'reference-live';rom=Rom.read(source_rom())
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    a=lambda name:symbols[name]&65535
    cold=bytearray(2048);cold[0]=0x88;cold[1]=0x1e
    video=bytes(2048+32)+bytes([0x18,0x71,0x23,0])+bytes([0xf0])*256;results=[]
    with TonePrimary(exe) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'fault-emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        def initialize():
            primary.reset();header=audio_original(MPU,rom,primary,0xcd33,bytes(cold),0,0)
            return header['after'],bytes([0x88,0x73,0x41,0x67,1,0x35,0x56,0x78])+primary.state()
        stop('main');emu.command('SD_RESET');stop('call_ready');emu.command('WRITE_MEM IO 110 0 0 0')
        state,device=initialize();complete=original(MPU,rom,primary,'complete-controlled',state,video,device,30000)
        count=len(complete['feed'])//8;assert count>9 and count<=64
        for fail in range(count):
            before,context=initialize();assert before==state and context==device
            bus=FaultBus(rom,state,video,device,primary,30000);bus.fail=fail
            cpu=MPU(memory=bus,pc=0x7000);bus.cpu=cpu;cpu.sp=0xfd;cpu.nmi()
            try:
                for _ in range(100000):bus.pc=cpu.pc;cpu.step()
            except Fault:pass
            else:raise AssertionError(('Reference failure not reached',fail))
            expected=bytes(bus[:2048]);picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+b'\0'+bus.oam
            expected_context=bus.device();packet=complete['feed'][:fail*8]+bytes([0x97])*(512-fail*8)
            for entry in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066'):
                stop('call_run');write_regions(emu,[('SPIRAM',0x10000,state),('SPIRAM',0x15000,video),('SPIRAM',0x1b000,packet),
                    ('SRAM',a('spy_device_context'),device),('SRAM',a('spy_nmi_status'),b'\xff'),('SRAM',a('nmi_io_count'),bytes([0,fail])),
                    ('SRAM',a('call_target'),struct.pack('<H',symbols[entry]//2)+bytes(7))])
                stop(entry)
                if entry=='spy_nmi_interrupt_8066':
                    emu.commands([f'WRITE_REG R{r} {(r*13+fail*23)&255}' for r in range(32)]+[f'WRITE_MEM IO 95 {255-fail}'])
                saved=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                regs=range(32) if entry=='spy_nmi_interrupt_8066' else (*range(2,18),28,29)
                for r in regs:assert saved['regs'][r]==after['regs'][r],(fail,entry,'ABI',r)
                if entry=='spy_nmi_interrupt_8066':
                    assert saved['sreg']==after['sreg']==255-fail
                    emu.commands(['WRITE_REG R1 0','WRITE_REG R24 0','WRITE_MEM IO 95 0'])
                else:assert after['regs'][24]==5
                stop('call_done');values,_=read_regions(emu,[('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),('SRAM',a('spy_device_context'),81),
                    ('SRAM',a('spy_nmi_status'),1),('SRAM',a('nmi_io_count'),1)])
                actual=values[0];assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(fail,entry,'RAM')
                assert values[1]==picture,(fail,entry,'Video/OAM')
                assert values[2]==expected_context,(fail,entry,'Counters/controls',[(i,x,y) for i,(x,y) in enumerate(zip(values[2],expected_context)) if x!=y][:16])
                if entry=='spy_nmi_interrupt_8066':assert values[3]==b'\5'
                assert values[4]==bytes([fail]);results.append(dict(failing_event=fail,source_pc=bus.pc,native_entry=entry))
    paths=('src/nmi.S','src/nmi.h','src/source_devices.S','src/source_devices.h','src/apu_tone_bus.S','src/apu_tone_bus.h',
        'src/apu_model.S','src/apu_envelope.S','src/apu_sweep.S','src/apu_triangle.S','tests/nmi_fixture.S','tools/check_tone_nmi.py',
        'tools/check_tone_nmi_faults.py','tools/check_nmi.py','tools/check_nmi_faults.py','tools/apu_tone_live.py')
    report=dict(passed=True,scope=__doc__,fault_boundaries=count,native_error_calls=len(results),device_state_bytes=81,
        active_original_music=True,source_start_clock=30000,sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths},
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(exe.read_bytes()).hexdigest(),results=results)
    write_if_changed(directory/'fault-report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: controlled NMI error prefixes, {count} boundaries / {len(results)} native calls',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
