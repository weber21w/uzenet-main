#!/usr/bin/env python3
"""Check all physical SPI-byte reads with stale hot snapshots and native ABI.

The expected RAM implementation is the existing separately qualified native
source_data backend, instantiated with an unwrapped physical SPI primitive.
Other addresses compare with the unwrapped primitive itself. No host supplies
per-call read values. This is a source-data contract probe, not a renderer.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from check_fat import build,write_memory
from mainloop_oracle import WorkEmulator
from rom import ROOT,source_rom,write_if_changed


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    directory=ROOT/'data/tests/banked-ppu';directory.mkdir(parents=True,exist_ok=True)
    reference=directory/'reference.S'
    write_if_changed(reference,'#define spy_data_read test_unwrapped_data_read\n'
        '#define spy_data_write test_unwrapped_data_write\n#define SpiRamReadU8 __real_SpiRamReadU8\n'
        '#include "'+str(ROOT/'src/source_data.S')+'"\n')
    sources=('src/banked_ppu.S','src/state_cache.S',str(reference.relative_to(ROOT)),
        'tests/banked_ppu_fixture.S',str(Path(args.kernel).resolve()/'spiram.s'))
    elf,syms=build(args,'banked-ppu',sources,('-DSPY_BANKED_STATE=1','-Wl,--wrap=SpiRamReadU8'))
    info=directory/'fixture.properties'
    write_if_changed(info,'name=Spy banked source read test\nauthor=Uzebox port project\nyear=2026\nspiram=2\n'
        +'dependency='+str(ROOT/'data/SpyVsSpy.dat')+'\n')
    subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(info)],
        cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    paths=(*sources,'src/source_data.S','src/state_access.h','src/storage_config.h','data/storage.inc',
        'src/source_abi.h','tools/check_banked_ppu.py','tools/check_fat.py','tools/mainloop_oracle.py','tools/emulator.py',
        'data/SpyVsSpy.dat')
    hashes={p:h(ROOT/p) for p in paths};a=lambda n:syms[n]&65535
    run=directory/'run';run.mkdir(exist_ok=True)
    if not (run/'coderom.bin').exists():(run/'coderom.bin').symlink_to('/dev/null')
    raw=bytearray((i*37+(i>>8)*19+11)&255 for i in range(0x20000))
    payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();raw[:len(payload)]=payload
    original=raw[0x10000:0x10800]
    with WorkEmulator(args.emulator,elf.with_suffix('.uze'),run) as emu:
        def stop(label):
            emu.command(f'RUN_TO {syms[label]//2}');emu.wait()
            assert emu.command('READ_REGS')['pc']&0x7fff==syms[label]//2
        stop('banked_probe_ready');write_memory(emu,'SPIRAM',0,raw)
        stop('banked_probe_loaded')
        hot=original[:256]+original[0x400:0x480]+original[0x7a0:0x7c0]
        assert emu.memory('SRAM',a('spy_oam'),416)==hot
        for begin,end in ((0,256),(0x400,0x480),(0x7a0,0x7c0)):
            raw[0x10000+begin:0x10000+end]=bytes(v^0xa7 for v in original[begin:end])
        write_memory(emu,'SPIRAM',0x10000,raw[0x10000:0x10800])
        guard=bytes((i*29+53)&255 for i in range(a('__bss_end'),0x1000))
        write_memory(emu,'SRAM',a('__bss_end'),guard)
        stop('test_banked_source_span');before=emu.command('READ_REGS')
        emu.commands(['PROFILE CLEAR','PROFILE ON',f'WATCH SET 0 SRAM W {a("spy_oam")} {a("spy_oam")+415}'])
        stop('banked_probe_done');after=emu.command('READ_REGS');emu.command('PROFILE OFF')
        assert emu.memory('SRAM',a('banked_probe_status'),1)==b'\0'
        assert all(before['regs'][r]==after['regs'][r] for r in (*range(1,18),28,29))
        count=emu.command(f'READ_PROFILE {syms["spy_banked_source_read"]//2} 1')['samples'][0]['hits']
        reference_count=emu.command(f'READ_PROFILE {syms["test_unwrapped_data_read"]//2} 1')['samples'][0]['hits']
        assert count==131072 and reference_count==2048,(count,reference_count)
        assert not emu.command('WATCH HIT').get('hit')
        assert emu.memory('SPIRAM',0,len(raw))==raw
        assert emu.memory('SRAM',a('spy_oam'),416)==hot
        assert emu.memory('SRAM',a('__bss_end'),len(guard))==guard
    assert hashes=={p:h(ROOT/p) for p in paths}
    report=dict(passed=True,scope=__doc__,sources=hashes,rom_sha256=h(source_rom()),
        fixture_elf_sha256=h(elf),fixture_uze_sha256=h(elf.with_suffix('.uze')),
        physical_reads=count,canonical_ram_reference_reads=reference_count,hot_bytes=416,
        hot_snapshot_poisoned=True,hot_writes_watched=True,spi_bytes_unchanged=len(raw),
        native_cycles=after['cycle']-before['cycle'],full_game_fit_qualified=False)
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 131072 physical reads, 2048 independent canonical reads, stale hot snapshots and ABI')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('kernel','packrom','emulator'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');main(p.parse_args())
