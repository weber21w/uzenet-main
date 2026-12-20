#!/usr/bin/env python3
"""Check partial-effect/error unwinding at every enclosing NMI device boundary.

Uses the already-built NMI fixture. Original host execution is stopped before
each deliberately rejected I/O; no NES hardware-failure behavior is claimed.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from apu_live import Primary
from check_audio_bus import read_regions,write_regions
from check_fat import write_memory
from check_nmi import Bus,original
from mainloop_oracle import WorkEmulator
from rom import ROOT,Rom,source_rom,write_if_changed


class Fault(Exception):pass
class FaultBus(Bus):
    def event(self,kind,address,value):
        if len(self.io)==self.fail:raise Fault()
        return super().event(kind,address,value)


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests/nmi';elf=directory/'nmi.elf';exe=directory/'reference-live'
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    s=lambda name:symbols[name]&65535
    state=bytearray((i*17+3)&255 for i in range(2048));state[0]=0x88;state[1]=0x1e
    state[7]=0;state[0xe2]=1;state=bytes(state)
    video=bytes(2048+32)+bytes([0x18,0x71,0x23,0])+bytes([0xf0])*256
    results=[]
    with Primary(exe) as primary,WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'fault-emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('call_ready')
        emu.command('WRITE_MEM IO 110 0 0 0')
        device=bytes([0x88,0x73,0x41,0x67,1,0x35,0x56,0x78])+primary.state()
        complete=original(MPU,Rom.read(source_rom()),primary,'complete',state,video,device,0)
        count=len(complete['feed'])//8;assert count==9
        for fail in range(count):
            primary.reset();bus=FaultBus(Rom.read(source_rom()),state,video,device,primary,0);bus.fail=fail
            cpu=MPU(memory=bus,pc=0x7000);bus.cpu=cpu;cpu.sp=0xfd;cpu.nmi()
            try:
                for _ in range(10000):bus.pc=cpu.pc;cpu.step()
            except Fault:pass
            else:raise AssertionError(('Reference fault not reached',fail))
            expected=bytes(bus[:2048]);picture=bytes(bus.nametables)+bytes(bus.palette)+bytes([bus.mask])+struct.pack('<H',bus.address)+b'\0'+bus.oam
            context=bus.device();packet=complete['feed'][:fail*8]+bytes([0x97])*(512-fail*8)
            for entry in ('spy_nmi_apply_8066','spy_nmi_interrupt_8066'):
                stop('call_run')
                write_regions(emu,[('SPIRAM',0x10000,state),('SPIRAM',0x15000,video),('SPIRAM',0x1b000,packet),
                    ('SRAM',s('spy_device_context'),device),('SRAM',s('spy_nmi_status'),b'\xff'),
                    ('SRAM',s('nmi_io_count'),bytes([0,fail])),('SRAM',s('call_target'),struct.pack('<H',symbols[entry]//2)+bytes(7))])
                stop(entry)
                if entry=='spy_nmi_interrupt_8066':
                    emu.commands([f'WRITE_REG R{r} {(r*13+fail*23)&255}' for r in range(32)]+[f'WRITE_MEM IO 95 {255-fail}'])
                before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
                regs=range(32) if entry=='spy_nmi_interrupt_8066' else (*range(2,18),28,29)
                for reg in regs:assert before['regs'][reg]==after['regs'][reg],(fail,entry,'ABI',reg)
                if entry=='spy_nmi_interrupt_8066':
                    assert before['sreg']==255-fail,('SREG input not set',fail,before['sreg'])
                    assert before['sreg']==after['sreg'];emu.commands(['WRITE_REG R1 0','WRITE_REG R24 0','WRITE_MEM IO 95 0'])
                else:assert after['regs'][24]==5
                stop('call_done')
                values,_=read_regions(emu,[('SPIRAM',0x10000,2048),('SPIRAM',0x15000,2340),('SRAM',s('spy_device_context'),60),
                    ('SRAM',s('spy_nmi_status'),1),('SRAM',s('nmi_io_count'),1)])
                actual=values[0]
                assert actual[:0x160]+actual[0x200:]==expected[:0x160]+expected[0x200:],(fail,entry,'RAM')
                assert values[1]==picture,(fail,entry,'Video/OAM')
                assert values[2]==context,(fail,entry,'Device/APU')
                if entry=='spy_nmi_interrupt_8066':assert values[3]==b'\5',(fail,'Saved fault status')
                assert values[4]==bytes([fail])
                results.append(dict(failing_event=fail,source_pc=bus.pc,native_entry=entry))
    paths=('src/nmi.S','src/nmi.h','src/source_devices.S','src/source_devices.h','tests/nmi_fixture.S',
        'tools/check_nmi_faults.py','tools/check_nmi.py','tools/apu_live.py')
    report=dict(passed=True,scope=__doc__,fault_boundaries=count,native_error_calls=len(results),results=results,
        sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths},
        fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),reference_executable_sha256=sha256(exe.read_bytes()).hexdigest())
    write_if_changed(directory/'fault-report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: NMI partial effects and error unwinding, {count} boundaries / {len(results)} native calls')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
