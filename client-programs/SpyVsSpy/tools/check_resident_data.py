#!/usr/bin/env python3
"""Verify the full-resident native data view at every source address.

RAM is authoritative in internal SRAM; SPI transfers are explicit snapshots.
Original PRG remains read-only SPI data, never executable source instructions.
The existing production renderer cannot share this allocation.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from resident_fixture import prepare
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    directory=ROOT/'data/tests/resident-data';generated=prepare(directory)
    sources=('src/resident_state.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S',generated[-1])
    paths=(*sources,'src/resident_state.h','src/state_access.h','src/storage_config.h','data/storage.inc',
           'tests/source_data_fixture.S','tools/check_resident_data.py','tools/resident_fixture.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'resident-data',(*sources,str(Path(args.kernel).resolve()/'spiram.s')),
                    ('-DSPY_BANKED_STATE=0','-Wl,-Tdata=0x800900'))
    assert symbols['spy_oam']==0x100 and symbols['__bss_start']>=0x800900 and symbols['__bss_end']<0x800f00
    rom=Rom.read(source_rom());initial=bytes((i*37+11)&255 for i in range(2048))
    expected=bytes((((i+0x1800)&255)*17+((i+0x1800)>>8)*13+99)&255 for i in range(2048))
    abi=[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),directory/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('data_ready')
        payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();assert emu.memory('SPIRAM',0,len(payload))==payload
        write_memory(emu,'SPIRAM',0x10000,initial)
        guards=[]
        for start,end in ((len(payload),0x10000),(0x10800,0x20000)):
            value=bytes((i*73+(i>>9)+31)&255 for i in range(start,end));write_memory(emu,'SPIRAM',start,value);guards.append((start,value))
        guard_start=symbols['__bss_end']&65535
        internal=bytes((i*29+53)&255 for i in range(guard_start,0xf00));write_memory(emu,'SRAM',guard_start,internal)
        def check_abi(name):
            stop(name);before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            registers=(*range(2,18),28,29) if name.startswith('spy_state_') else (*range(2,18),20,21,22,23,28,29,30,31)
            for r in registers:assert before['regs'][r]==after['regs'][r],(name,'ABI',r)
            assert after['regs'][1]==0;abi.append(name)
        for name in ('spy_state_load','spy_data_read','spy_data_write'):check_abi(name)
        stop('resident_data_rom_ready')
        for phase in ('miss','hit'):
            stop('spy_data_read');emu.command('WRITE_REG R21 167');before=emu.command('READ_REGS')
            emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(2,18),20,21,22,23,28,29,30,31):assert before['regs'][r]==after['regs'][r],(phase,'ROM ABI',r)
            assert after['regs'][1]==0
        check_abi('spy_state_commit')
        stop('data_done');status=emu.memory('SRAM',symbols['data_status']&65535,4)
        assert status[0]==1,('Resident data view failed',list(status))
        assert emu.memory('SPIRAM',0x10000,2048)==expected
        assert emu.memory('SRAM',0x100,2048)==expected
        assert emu.memory('SRAM',guard_start,len(internal))==internal
        assert emu.memory('SPIRAM',0,len(payload))==payload
        for start,value in guards:assert emu.memory('SPIRAM',start,len(value))==value,hex(start)
        assert emu.command('READ_REGS')['regs'][1]==0
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,ram_mirror_reads=8192,ram_mirror_writes_and_readbacks=8192,rom_reads_and_ignored_writes=32768,unsupported_io_reads_and_writes=24576,canonical_state_bytes_compared=2048,source_sram_base=0x100,sources=hashes,abi_entries=abi,rom_abi_paths=['cache-miss','cache-hit'],fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),external_guard_bytes=len(payload)+sum(len(v) for _,v in guards),production_renderer_integrated=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: resident source data view, every 16-bit address, all RAM mirrors, full snapshot and guards',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--packrom',required=True);p.add_argument('--kernel',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
