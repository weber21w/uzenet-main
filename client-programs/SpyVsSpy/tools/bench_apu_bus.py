#!/usr/bin/env python3
"""Measure verified timestamped counter APIs without raster/synthesis/scheduler.

Selected source-state and timestamp boundaries are not worst-case game bounds.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed

SELECTED={'abi/reset','abi/write','abi/status','abi/advance',
 'frame-0-0-7457/edge','frame-0-0-14913/edge','frame-0-0-29828/read','frame-0-0-65535/edge',
 'frame-128-0-37281/edge','frame-128-1-65535/edge','frame-192-1-3/mode',
 'time/backward-1','time/backward-2','time/backward-3','time/write-gap','time/resume',
 'read-unsupported-65535','wrap/max','wrap/write','wrap/one'}

def main(args):
    directory=ROOT/'data/tests/apu-bus';report=json.loads((directory/'report.json').read_text());assert report['passed']
    for p,digest in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
    elf=directory/'apu-bus.elf';archive=(directory/'records.bin').read_bytes()
    assert sha256(archive).hexdigest()==report['record_archive_sha256']
    assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
    assert len(archive)==len(report['results'])*116 and SELECTED<=set(report['results'])
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    functions=('spy_apu_bus_reset','spy_apu_bus_write','spy_apu_bus_read','spy_apu_bus_sync');results=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('call_ready')
        for index,label in enumerate(report['results']):
            if label not in SELECTED:continue
            if results:stop('call_run')
            record=archive[index*116:(index+1)*116];state=record[:52];packet=record[52:60];expected=record[60:]
            write_memory(emu,'SRAM',symbols['bus_state']&65535,state)
            write_memory(emu,'SRAM',symbols['command_count']&65535,b'\1')
            write_memory(emu,'SRAM',symbols['command_buffer']&65535,packet)
            name=functions[packet[0]];stop(name);begin=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();end=emu.command('READ_REGS');stop('call_done')
            assert emu.memory('SRAM',symbols['output_buffer']&65535,56)==expected,label
            result=dict(name=label,function=name,native_avr_cycles=end['cycle']-begin['cycle']);results.append(result)
            print(label,result['native_avr_cycles'],'AVR clocks',flush=True)
    write_if_changed(ROOT/'data/tests/apu-bus-benchmark.json',json.dumps(dict(passed=True,scope=__doc__,oracle_report_sha256=sha256((directory/'report.json').read_bytes()).hexdigest(),checker_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),results=results),indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
