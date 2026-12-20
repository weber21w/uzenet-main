#!/usr/bin/env python3
"""Measure verified player stages with raster/full NMI/audio disabled.

These are CLI path costs, not worst-case gameplay or rollback deadlines.
Original instruction work and injected video callbacks are reported separately.
"""
import argparse
from hashlib import sha256
import importlib
import json
from pathlib import Path
import struct
import subprocess
import sys
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());results=[];verified={}
    for family,module_name,extra_names in (
            ('player-update','check_player_update',{'script-request-0-6','overlap-both-127-1-1'}),
            ('player-actions','check_player_actions',{'cycle-enter-0-0-0','map-exit-9-32-0-0','item-8-0-5'}),
            ('player-actions-fast','check_player_actions',{'cycle-enter-0-0-0','map-exit-9-32-0-0','item-8-0-5'})):
        module=importlib.import_module(module_name)
        oracle=importlib.import_module('menu_oracle' if family.startswith('player-actions') else 'source_call_oracle')
        directory=ROOT/'data/tests'/family;path=directory/'report.json'
        report=json.loads(path.read_text());assert report['passed']
        for p,h in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
        verified[family]=sha256(path.read_bytes()).hexdigest()
        elf=directory/(family+'.elf')
        assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
        symbols={p[2]:int(p[0],16) for l in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3}
        selected=[row for row in module.cases(rom) if row[0].startswith('entry-') or row[0] in extra_names]
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
            def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            stop('main');emu.command('SD_RESET');stop('call_ready')
            for index,row in enumerate(selected):
                if family.startswith('player-actions'):name,kind,actor,argument,before,video,pads=row
                else:
                    name,kind,actor,before,video,pads=row;argument=0
                cpus=[]
                def measured(**kwargs):
                    cpu=MPU(**kwargs);cpus.append(cpu);return cpu
                spec=module.FUNCTIONS[kind]
                if family.startswith('player-actions'):
                    after,expected_video,waits,samples,_,delays=oracle.reference(measured,rom,spec,actor,argument,before,video,pads,extra_waits=(0xdd7e,))
                else:
                    after,expected_video,waits,samples,_=oracle.reference(measured,rom,spec,actor,before,video,pads)
                    delays=(0,0,0)
                if index:stop('call_run')
                write_memory(emu,'SPIRAM',0x10000,before);write_memory(emu,'SPIRAM',0x15000,video)
                if family.startswith('player-actions'):
                    assert len(pads)==3
                    write_memory(emu,'SRAM',symbols['call_stream_len']&4095,bytes(2))
                    packet=struct.pack('<HBBBB',symbols[spec[1]]//2,actor,argument,0,0)+pads
                else:packet=struct.pack('<HBBB',symbols[spec[1]]//2,actor,0,0)+pads
                write_memory(emu,'SRAM',symbols['call_target']&4095,packet)
                stop(spec[1]);begin=emu.command('READ_REGS')
                emu.command('STEP_OUT');emu.wait();end=emu.command('READ_REGS')
                stop('call_done');assert emu.memory('SRAM',symbols['call_status']&4095,1)==b'\0'
                actual=emu.memory('SPIRAM',0x10000,2048)
                assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],name
                assert emu.memory('SPIRAM',0x15000,2084)==expected_video,name
                cycles=end['cycle']-begin['cycle']
                results.append({'family':family,'fixture':name,'function':spec[1],
                                'native_avr_cycles':cycles,'original_body_cycles':cpus[0].processorCycles,
                                'original_injected_video_cycles':sum(c.processorCycles for c in cpus[1:]),
                                'video_callbacks':waits,'pad_samples':samples,
                                'fade_short':delays[0],'fade_long':delays[1],'fade_source_cycles':delays[2]})
                print(spec[1],name,cycles,'AVR cycles',flush=True)
    write_if_changed(ROOT/'data/tests/players-benchmark.json',json.dumps(
        {'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'oracle_report_sha256':verified,
         'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest(),'results':results},indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
