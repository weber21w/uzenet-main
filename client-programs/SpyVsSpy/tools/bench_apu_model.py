#!/usr/bin/env python3
"""Measure verified native APU counter APIs, excluding raster/synthesis/work clock.

Uses original compiled Mesen states immediately before selected operations.
These selected costs are not whole-game deadlines or worst-case bounds.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from apu_model_vectors import cases
from check_fat import write_memory
from emulator import Emulator
from rom import ROOT,write_if_changed


def main(args):
    directory=ROOT/'data/tests/apu-model';report=json.loads((directory/'report.json').read_text());assert report['passed']
    for p,digest in report['sources'].items():assert sha256((ROOT/p).read_bytes()).hexdigest()==digest,p
    elf=directory/'apu-model.elf';reference=directory/'reference'
    assert sha256(elf.read_bytes()).hexdigest()==report['fixture_elf_sha256']
    assert sha256(reference.read_bytes()).hexdigest()==report['reference_executable_sha256']
    rows=cases();raw=b''.join(p for _,p in rows)
    expected=subprocess.run([str(reference)],input=raw,stdout=subprocess.PIPE,check=True).stdout
    assert sha256(raw).hexdigest()==report['event_stream_sha256'] and sha256(expected).hexdigest()==report['expected_stream_sha256']
    selected={'abi/reset','abi/write','abi/status','abi/advance','register-4003-255/write','register-4003-255/commit',
              'frame-0-0-7457/edge','frame-0-0-14913/edge','frame-0-0-29829/edge','frame-0-0-65535/edge',
              'frame-128-0-37281/edge','frame-128-1-65535/edge','frame-192-1-3/mode',
              'frame-0-0-29828/read','frame-0-0-29828/same-clock','frame-0-0-29828/next-clock',
              'race-0-0-24-14912-reload/tick-0','race-0-1-24-14912-halt/tick-0','unsupported-65535'}
    assert selected<={label for label,_ in rows}
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    functions=('spy_apu_reset','spy_apu_write','spy_apu_status','spy_apu_advance');results=[]
    with Emulator(args.emulator,elf.with_suffix('.uze'),directory/'benchmark') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('call_ready')
        for index,(label,packet) in enumerate(rows):
            if label not in selected:continue
            if results:stop('call_run')
            state=expected[(index-1)*52+4:index*52] if index else bytes(48)
            write_memory(emu,'SRAM',symbols['model_state']&4095,state)
            write_memory(emu,'SRAM',symbols['command_count']&4095,b'\1')
            write_memory(emu,'SRAM',symbols['command_buffer']&4095,packet)
            stop(functions[packet[0]]);begin=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();end=emu.command('READ_REGS');stop('call_done')
            assert emu.memory('SRAM',symbols['output_buffer']&4095,52)==expected[index*52:(index+1)*52],label
            result={'name':label,'function':functions[packet[0]],'native_avr_cycles':end['cycle']-begin['cycle']}
            results.append(result);print(label,result['native_avr_cycles'],'AVR clocks',flush=True)
    write_if_changed(ROOT/'data/tests/apu-model-benchmark.json',json.dumps({'passed':True,'scope':__doc__,
        'oracle_report_sha256':sha256((directory/'report.json').read_bytes()).hexdigest(),
        'checker_sha256':sha256(Path(__file__).read_bytes()).hexdigest(),'results':results},indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-')
    main(p.parse_args())
