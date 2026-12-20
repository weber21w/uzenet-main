#!/usr/bin/env python3
"""Measure publication and complete-menu costs with verified buffered routing.

CLI body costs include explicit video-only test callbacks and exclude physical
raster/full NMI/audio work. No gameplay deadline or interrupt-phase claim.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from check_fat import write_memory
from check_menu import FUNCTIONS
from check_oam_publish import cases as oam_cases
from menu_vectors import cases as menu_cases
from menu_oracle import reference
from emulator import Emulator
from rom import ROOT,Rom,source_rom,write_if_changed


def measure(args,name,rom,rows):
    from py65.devices.mpu6502 import MPU
    directory=ROOT/'data/tests'/name
    elf=directory/(name+'.elf')
    report=json.loads((directory/'report.json').read_text())
    assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output(
        [args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    results=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
        emu.command(f"RUN_TO {symbols['main']//2}");emu.wait()
        emu.command('SD_RESET')
        emu.command(f"RUN_TO {symbols['call_ready']//2}");emu.wait()
        for index,(label,spec,vector) in enumerate(rows):
            _,_,actor,argument,before,video,pads=vector
            after,expected_video,waits,samples,value,delays=reference(MPU,rom,spec,actor,argument,before,video,pads)
            if index:
                emu.command(f"RUN_TO {symbols['call_run']//2}");emu.wait()
            write_memory(emu,'SPIRAM',0x10000,before)
            write_memory(emu,'SPIRAM',0x15000,video)
            write_memory(emu,'SRAM',symbols['call_stream_len']&65535,bytes(2))
            write_memory(emu,'SRAM',symbols['call_target']&65535,
                         struct.pack('<HBBBB',symbols[spec[1]]//2,actor,argument,0,0)+pads[:3])
            emu.command(f"RUN_TO {symbols[spec[1]]//2}");emu.wait()
            begin=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait()
            end=emu.command('READ_REGS')
            emu.command(f"RUN_TO {symbols['call_done']//2}");emu.wait()
            assert emu.memory('SRAM',symbols['call_status']&65535,1)==b'\0',label
            actual=emu.memory('SPIRAM',0x10000,2048)
            assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],label
            assert emu.memory('SPIRAM',0x15000,2084)==expected_video,label
            assert struct.unpack('<HH',emu.memory('SRAM',symbols['call_waits']&65535,4))==(waits,samples),label
            cycles=(end['cycle']-begin['cycle'])&0xffffffff
            results.append({'name':label,'fixture':name,'function':spec[1],'native_avr_cycles':cycles,
                            'video_callbacks':waits,'pad_samples':samples})
            print(f'{label}: {cycles} AVR cycles',flush=True)
    return results


def main(args):
    if args.py65_path: sys.path.insert(0,str(Path(args.py65_path).resolve()))
    hashes={}
    for name in ('oam-publish','fast-graphics','menu-state','menu-render','menu-menu','menu-captures'):
        path=ROOT/'data/tests'/name/'report.json';d=json.loads(path.read_text())
        assert d['passed']
        for p,h in d['sources'].items(): assert sha256((ROOT/p).read_bytes()).hexdigest()==h,(name,p)
        hashes[name]=sha256(path.read_bytes()).hexdigest()
    rom=Rom.read(source_rom())
    vector=oam_cases(rom)[7]
    rows=[('baseline-service7',(0x8f37,'spy_gfx_service_8f37',None,'a'),vector),
          ('buffered-service7',(0x8f37,'spy_gfx_fast_8f37',None,'a'),vector),
          ('buffered-publish',(0x9085,'spy_oam_publish_9085',None),vector)]
    results=measure(args,'oam-publish',rom,rows)
    for name in ('menu-menu','fast-graphics'):
        vectors=menu_cases(rom)
        results+=measure(args,name,rom,[(name+'-screen',FUNCTIONS[0],vectors[0]),
                                        (name+'-iteration',FUNCTIONS[1],vectors[1])])
    write_if_changed(ROOT/'data/tests/oam-publish/benchmark.json',json.dumps(
        {'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'oracle_report_sha256':hashes,
         'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest(),'results':results},indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True)
    p.add_argument('--py65-path')
    p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
