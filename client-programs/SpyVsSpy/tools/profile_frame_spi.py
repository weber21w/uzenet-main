#!/usr/bin/env python3
"""Observe SPI call arguments for one native work pass without changing code."""
import argparse
from collections import Counter
from hashlib import sha256
import json
import subprocess
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(a):
    target='SpyRam13' if a.ram13 else 'SpyFrame'
    elf=ROOT/'default'/(target+'.elf');d=ROOT/'data/tests'/('ram13-spi-'+a.phase+('-'+a.tag if a.tag else '') if a.ram13 else 'frame-spi');sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    input_hash=sha256(elf.read_bytes()).hexdigest();tool=sha256(open(__file__,'rb').read()).hexdigest();names=('SpiRamReadU8','SpiRamWriteU8','SpiRamReadInto','SpiRamWriteFrom');pc_names={sy[n]//2:n for n in names};counts=Counter();bytes_=Counter();records=[]
    tick_end='spy_frame_logic_done' if 'spy_frame_logic_done' in sy else 'spy_frame_present'
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator',filename='SpyVsSpy.uze') as emu:
        def run(name):emu.command(f'RUN_TO {sy[name]//2}');emu.wait();return emu.command('READ_REGS')
        run('main');emu.command('SD_RESET');run('spy_frame_initialized');run('spy_frame_published');run('spy_frame_game_begin' if a.phase=='game' else 'spy_frame_game_done')
        for name in names:emu.command(f'BREAK SET {sy[name]//2}')
        while True:
            r=run('spy_frame_game_done' if a.phase=='game' else tick_end);pc=r['pc']&32767
            if pc==sy['spy_frame_game_done' if a.phase=='game' else tick_end]//2:break
            assert pc in pc_names,(pc,r);name=pc_names[pc];regs=r['regs'];address=(regs[24]&1)*65536+regs[22]+regs[23]*256;length=regs[18]+regs[19]*256 if name in names[2:] else 1
            region=('state-'+hex(address-0x10000>>8) if 0x10000<=address<0x10800 else 'PRG' if 96<=address<96+32768 else 'PPU' if 0x15000<=address<0x15a00 else hex(address>>8))
            key=name+':'+region;counts[key]+=1;bytes_[key]+=length
            record=dict(function=name,address=address,length=length)
            if name=='SpiRamWriteU8':record['value']=regs[20]
            records.append(record)
            emu.command(f'BREAK CLEAR {pc}');emu.command('STEP_INTO');emu.wait();emu.command(f'BREAK SET {pc}')
            assert len(records)<10000
    assert sha256(elf.read_bytes()).hexdigest()==input_hash
    write_if_changed(d/'report.json',json.dumps(dict(passed=True,elf_sha256=input_hash,tool_sha256=tool,counts=counts,bytes=bytes_,records=records),indent=2)+'\n');print('SPI operations:',dict(counts),flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--ram13',action='store_true');p.add_argument('--phase',choices=('game','tick'),default='game');p.add_argument('--tag',default='');main(p.parse_args())
