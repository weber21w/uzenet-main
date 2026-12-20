#!/usr/bin/env python3
"""Verify live-source/SPI read routing at all 131072 physical SPI addresses.

The 2 KiB active source image deliberately differs from the external snapshot.
This checks the AVR adapter and actual emulated SPI device, not scanout/NMI
placement or production game integration.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(args):
    sources=('src/resident_ppu.S','src/storage_spi.S','src/storage_fat.S','src/storage_load.S','tests/resident_ppu_fixture.S')
    paths=(*sources,'src/resident_state.h','src/storage_config.h','data/storage.inc','tools/check_resident_ppu.py')
    hashes={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths}
    elf,symbols=build(args,'resident-ppu',(*sources,str(Path(args.kernel).resolve()/'spiram.s')),
        ('-DSPY_BANKED_STATE=0','-Wl,-Tdata=0x800900,--wrap=SpiRamReadU8'))
    spi=bytes(((i&255)*37+((i>>8)&255)*13+(i>>16)*73+11)&255 for i in range(0x20000))
    active=bytes(((i&255)*17+(i>>8)*19+5)&255 for i in range(2048))
    assert active!=spi[0x10000:0x10800]
    abi=[]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),elf.parent/'emulator') as emu:
        def stop(name):emu.command(f"RUN_TO {symbols[name]//2}");emu.wait()
        stop('main');emu.command('SD_RESET');stop('adapter_ready')
        write_memory(emu,'SPIRAM',0,spi);write_memory(emu,'SRAM',0x100,active)
        start=symbols['__bss_end']&65535;guard=bytes((i*29+53)&255 for i in range(start,0x1000));write_memory(emu,'SRAM',start,guard)
        for kind in ('external','internal'):
            if kind=='internal':stop('adapter_internal_ready')
            stop('spy_resident_source_read');before=emu.command('READ_REGS');emu.command('STEP_OUT');emu.wait();after=emu.command('READ_REGS')
            for r in (*range(24),26,27,28,29,30,31):assert before['regs'][r]==after['regs'][r],(kind,'ABI',r)
            assert after['regs'][1]==0 and after['regs'][25]==0;abi.append(kind)
        stop('adapter_done');status=emu.memory('SRAM',symbols['adapter_status']&65535,4);assert status[0]==1,list(status)
        assert emu.memory('SRAM',0x100,2048)==active
        assert emu.memory('SRAM',start,len(guard))==guard
        assert emu.memory('SPIRAM',0,len(spi))==spi
        assert emu.command('READ_REGS')['regs'][1]==0
    assert hashes=={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in hashes}
    report=dict(passed=True,scope=__doc__,physical_addresses=0x20000,live_source_addresses=2048,external_addresses=0x20000-2048,source_and_snapshot_deliberately_different=True,all_external_bytes_preserved=True,sources=hashes,fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),abi_paths=abi,source_sram_base=0x100,production_raster_integrated=False)
    write_if_changed(elf.parent/'report.json',json.dumps(report,indent=2)+'\n');print('PASS: resident PPU source adapter, all 131072 physical addresses and ABI/guards',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--kernel',required=True);p.add_argument('--packrom',required=True);p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
