#!/usr/bin/env python3
"""Measure verified setup routines with raster/full NMI/audio disabled.

The intro-wait fixture exits on a fresh Start edge, rather than timing out.
Source instruction work and explicit video callbacks are reported separately.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from check_fat import write_memory
from check_setup import FUNCTIONS
from emulator import Emulator
from setup_oracle import reference
from setup_vectors import cases
from rom import ROOT, Rom, source_rom, write_if_changed


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    hashes={}
    for name in ('setup-maps','setup-hud','setup-setup','setup-captures','setup-timeout'):
        path=ROOT/'data/tests'/name/'report.json'
        data=json.loads(path.read_text())
        assert data['passed']
        for p,h in data['sources'].items(): assert sha256((ROOT/p).read_bytes()).hexdigest()==h,(name,p)
        hashes[name]=sha256(path.read_bytes()).hexdigest()
    directory=ROOT/'data/tests/setup-setup'
    elf=directory/'setup-setup.elf'
    assert sha256(elf.read_bytes()).hexdigest()==json.loads((directory/'report.json').read_text())['fixture_elf_sha256']
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    rom=Rom.read(source_rom())
    results=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command('SD_RESET')
        emu.command(f"RUN_TO {symbols['call_ready']//2}")
        emu.wait()
        for index,(name,kind,actor,argument,before,video,pads) in enumerate(cases(rom)[:28]):
            if kind==15:
                before=bytearray(before)
                before[0x40c:0x413]=bytes([0x25]*6+[0x80])
                before=bytes(before)
                name+='-valid-health-string'
            if kind==6:
                room=json.loads((ROOT/'data/rooms/metadata.json').read_text())['levels'][0]['active_cells'][0]
                before=bytearray(before)
                before[0x8c],before[0x8d]=room['x'],room['y']
                before=bytes(before)
                argument=room['index']
                name+='-active-room'
            cpus=[]
            def measured_mpu(**kwargs):
                cpu=MPU(**kwargs)
                cpus.append(cpu)
                return cpu
            spec=FUNCTIONS[kind]
            after,expected_video,waits,samples,value,delays=reference(measured_mpu,rom,spec,actor,argument,before,video,pads)
            if index:
                emu.command(f"RUN_TO {symbols['call_run']//2}")
                emu.wait()
            write_memory(emu,'SPIRAM',0x10000,before)
            write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',symbols['call_target']&65535,
                         struct.pack('<HBBBB',symbols[spec[1]]//2,actor,argument,0,0)+pads)
            emu.command(f"RUN_TO {symbols[spec[1]]//2}")
            emu.wait()
            begin=emu.command('READ_REGS')
            emu.command('STEP_OUT')
            emu.wait()
            end=emu.command('READ_REGS')
            emu.command(f"RUN_TO {symbols['call_done']//2}")
            emu.wait()
            assert emu.memory('SRAM',symbols['call_status']&65535,1)==b'\0'
            actual=emu.memory('SPIRAM',0x10000,2048)
            assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],name
            assert emu.memory('SPIRAM',0x15000,2084)==expected_video,name
            cycles=end['cycle']-begin['cycle']
            results.append({'function':spec[1],'fixture':name,'native_avr_cycles':cycles,
                            'original_body_cycles':cpus[0].processorCycles,
                            'original_injected_video_cycles':sum(c.processorCycles for c in cpus[1:]),
                            'video_callbacks':waits,'pad_samples':samples,'fade_short':delays[0],'fade_long':delays[1],'fade_source_cycles':delays[2]})
            print(f'{spec[1]}: {cycles} AVR cycles, {waits} video callbacks',flush=True)
    report={'passed':True,'rom_sha256':rom.digest,'scope':__doc__,'oracle_report_sha256':hashes,
            'fixture_elf_sha256':sha256(elf.read_bytes()).hexdigest(),
            'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest(),'results':results}
    write_if_changed(directory/'benchmark.json',json.dumps(report,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
