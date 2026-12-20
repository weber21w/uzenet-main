#!/usr/bin/env python3
"""Measure verified native room-effect and transition paths with raster/full NMI/audio disabled.

CLI timings exclude the source-work scheduler and are not worst-case bounds.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import sys
from check_fat import write_memory
from check_transitions import FUNCTIONS
from transition_vectors import cases
from menu_oracle import reference
from emulator import Emulator
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    if args.py65_path:sys.path.insert(0,str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    rom=Rom.read(source_rom());results=[];hashes={}
    selected={'effect-item-12-0-5','effect-item-1-32-12','effect-count-0-0-1-0',
              'room-cross-2-17-1','floor-detect-2-17-0-1',
              'floor-detect-2-17-1-0','floor-finish-2-17-0-1',
              'floor-finish-2-17-1-0','stage-2-17'}
    rows=[v for v in cases(rom) if v[0].startswith('entry-') or v[0] in selected]
    assert selected<=set(v[0] for v in rows)
    by_name={v[0]:v for v in rows}
    for name in ('room-cross-2-17-1','floor-detect-2-17-0-1',
                 'floor-detect-2-17-1-0','floor-finish-2-17-0-1','floor-finish-2-17-1-0'):
        row=by_name[name]
        for flags in (1,2,3,7):
            before=bytearray(row[4]);before[row[2]+0x39]=flags
            before[0x7b9:0x7c3]=bytes([255])*10
            rows.append((f'combined-{name}-effect-{flags}',*row[1:4],bytes(before),*row[5:]))
    for actor in (0,32):
        row=next(v for v in cases(rom) if v[0]==f'effect-item-12-{actor}-5')
        for view in (1,2):
            before=bytearray(row[4]);before[0x8b]=view;before[0xbe]=view
            other=actor^32
            before[other+0x22:other+0x25]=before[actor+0x22:actor+0x25]
            before[0x7b9:0x7c3]=bytes([255])*10
            rows.append((f'combined-expire-{actor}-view-{view}',*row[1:4],bytes(before),*row[5:]))
    for suite in ('poison','world'):
        family='transitions-'+suite;directory=ROOT/'data/tests'/family
        report=json.loads((directory/'report.json').read_text());assert report['passed']
        for p,h in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
        hashes[family]=sha256((directory/'report.json').read_bytes()).hexdigest()
        elf=directory/(family+'.elf')
        assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
        symbols={p[2]:int(p[0],16) for l in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=l.split())==3}
        inputs=[v for v in rows if (v[1]<15)==(suite=='poison')]
        with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
            def stop(name):emu.command(f'RUN_TO {symbols[name]//2}');emu.wait()
            stop('main');emu.command('SD_RESET');stop('call_ready')
            for index,(name,kind,actor,argument,before,video,pads) in enumerate(inputs):
                cpus=[]
                def measured(**kwargs):
                    cpu=MPU(**kwargs);cpus.append(cpu);return cpu
                spec=FUNCTIONS[kind]
                after,expected_video,waits,samples,_,delays=reference(measured,rom,spec,actor,argument,before,video,pads,extra_waits=(0xdd7e,))
                if index:stop('call_run')
                write_memory(emu,'SPIRAM',0x10000,before);write_memory(emu,'SPIRAM',0x15000,video)
                assert len(pads)==3
                write_memory(emu,'SRAM',symbols['call_stream_len']&4095,bytes(2))
                packet=struct.pack('<HBBBB',symbols[spec[1]]//2,actor,argument,0,0)+pads
                write_memory(emu,'SRAM',symbols['call_target']&4095,packet)
                stop(spec[1]);begin=emu.command('READ_REGS')
                emu.command('STEP_OUT');emu.wait();end=emu.command('READ_REGS')
                stop('call_done');assert emu.memory('SRAM',symbols['call_status']&4095,1)==b'\0'
                actual=emu.memory('SPIRAM',0x10000,2048)
                assert actual[:0x160]+actual[0x200:]==after[:0x160]+after[0x200:],name
                assert emu.memory('SPIRAM',0x15000,2084)==expected_video,name
                cycles=end['cycle']-begin['cycle']
                results.append({'fixture':name,'function':spec[1],'native_avr_cycles':cycles,
                                'original_body_cycles':cpus[0].processorCycles,
                                'original_injected_video_cycles':sum(c.processorCycles for c in cpus[1:]),
                                'video_callbacks':waits,'pad_samples':samples,
                                'fade_short':delays[0],'fade_long':delays[1],'fade_source_cycles':delays[2]})
                print(spec[1],name,cycles,'AVR cycles',flush=True)
    write_if_changed(ROOT/'data/tests/transitions-benchmark.json',json.dumps(
        {'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'oracle_report_sha256':hashes,
         'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest(),'results':results},indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',required=True);p.add_argument('--py65-path');p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
