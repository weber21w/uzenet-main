#!/usr/bin/env python3
"""Run cached original-PRG reads and exact LPM register/SREG ABI on AVR/SPI.

No live raster/IRQ or production source clock is supplied by this CLI fixture.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
from check_fat import build, write_memory
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


def h(path): return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    sources = ('src/rom_lookups.S', 'src/storage_spi.S', 'src/storage_fat.S',
        'src/storage_load.S', str(Path(args.kernel).resolve()/'spiram.s'), 'tests/rom_lookup_fixture.S')
    # Preserve the SDK SPI primitive's command/address delays. The integration
    # builders protect its object separately; this simple fixture disables
    # linker relaxation for the entire link.
    flags = ('-Wl,-u,lookup_sweep,'+','.join('--undefined=lookup_'+kind+'_'+str(reg)
        for kind in ('plain', 'post') for reg in range(18, 24)),)
    elf, symbols = build(args, 'rom-lookups', sources, flags)
    directory = elf.parent; rom = Rom.read(source_rom())
    paths = (*sources, 'src/rom_lookups.h', 'src/storage_config.h', 'data/storage.inc',
        'tools/check_rom_lookups.py', 'tools/check_fat.py', 'tools/emulator.py')
    hashes = {p: h(ROOT/p) for p in paths}
    cycles = []; checked = 0
    payload = (ROOT/'data/SpyVsSpy.dat').read_bytes()
    with Emulator(args.emulator, elf.with_suffix('.uze'), directory/'emulator') as emu:
        def stop(name):
            emu.command(f'RUN_TO {symbols[name]//2}'); emu.wait()
        stop('main'); emu.command('SD_RESET'); stop('lookup_ready')
        assert emu.memory('SPIRAM', 0, len(payload)) == payload
        flash = emu.memory('FLASH', 0, 65536)
        emu.command('WRITE_MEM IO 110 0 0 0')
        guard_start = max(0x400, symbols['__bss_end']&65535)
        guard = bytes((i*37+19)&255 for i in range(guard_start, 0x1000))
        write_memory(emu, 'SRAM', guard_start, guard)
        for kind in ('plain', 'post'):
            for reg in range(18, 24):
                symbol = f'lookup_{kind}_{reg}'
                for seed in range(256):
                    stop('lookup_run')
                    write_memory(emu, 'SRAM', symbols['lookup_target']&65535,
                        struct.pack('<H', symbols[symbol]//2))
                    stop(symbol)
                    cpu = 0x8000+((seed*131+reg*257)&32767)
                    # Include the increment carry and source ROM endpoint.
                    if seed in (0, 1, 2): cpu = (0x80ff, 0xffff, 0x8000)[seed]
                    registers = [(n*47+seed*13)&255 for n in range(32)]
                    registers[30] = cpu&255; registers[31] = cpu>>8
                    emu.commands([f'WRITE_REG R{n} {v}' for n, v in enumerate(registers)]+
                        [f'WRITE_MEM IO 95 {seed}'])
                    before = emu.command('READ_REGS')
                    emu.command('STEP_OUT'); emu.wait(); after = emu.command('READ_REGS')
                    expected = list(registers); expected[reg] = rom.prg[cpu-0x8000]
                    if kind == 'post':
                        pointer = (cpu+1)&65535; expected[30] = pointer&255; expected[31] = pointer>>8
                    assert after['regs'] == expected, (symbol, seed, cpu, after['regs'], expected)
                    assert after['sreg'] == seed, (symbol, seed, after['sreg'])
                    cycles.append(after['cycle']-before['cycle']); checked += 1
                    emu.command('WRITE_REG R1 0'); emu.command('WRITE_MEM IO 95 0')
                    stop('lookup_done')
                print(f'PASS: {symbol}, 256 SREG/all-register seeds', flush=True)
        stop('lookup_run')
        write_memory(emu, 'SRAM', symbols['lookup_target']&65535, struct.pack('<H', symbols['lookup_sweep']//2))
        stop('lookup_done')
        assert emu.memory('SPIRAM', 0x10000, 32768) == rom.prg
        assert emu.memory('SPIRAM', 0, len(payload)) == payload
        assert emu.memory('FLASH', 0, 65536) == flash
        assert emu.memory('SRAM', guard_start, len(guard)) == guard
    assert hashes == {p: h(ROOT/p) for p in paths}
    report = dict(passed=True, scope=__doc__, sources=hashes, rom_sha256=rom.digest,
        elf_sha256=h(elf), payload_sha256=sha256(payload).hexdigest(),
        register_seed_calls=checked, sreg_values=list(range(256)), prg_bytes_checked=32768,
        runtime_flash_unchanged=True, cached_payload_unchanged=True, internal_guard_bytes=len(guard),
        wrapper_cycles_min=min(cycles), wrapper_cycles_max=max(cycles),
        production_irq_qualified=False, production_raster_integrated=False)
    write_if_changed(directory/'report.json', json.dumps(report, indent=2)+'\n')
    print(f'PASS: {checked} full register/SREG calls and all 32768 original PRG bytes', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'kernel', 'packrom'): p.add_argument('--'+name, required=True)
    p.add_argument('--avr-prefix', default='avr-'); main(p.parse_args())
