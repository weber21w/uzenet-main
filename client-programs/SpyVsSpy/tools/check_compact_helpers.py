#!/usr/bin/env python3
"""Check pooled native pointers and inline-address AVR helper contracts.

Every ZP offset and every SREG value is compared with the original three
pointer instructions at eight bases. Inline-address helpers use native test
data services to check operands, return PCs and register contracts. Full game
oracles separately check actual RAM/ROM semantics; this is not gameplay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
from check_fat import build, write_memory
from generate_compact_native import pointer_helpers
from mainloop_oracle import WorkEmulator
from rom import ROOT, source_rom, write_if_changed


def fixture():
    text = '''#include <avr/io.h>
.section .bss
.global compact_probe_mode
compact_probe_mode: .skip 1
.section .text.main,"ax",@progbits
.global main,compact_probe_ready,compact_probe_done
main:
    cli
compact_probe_ready:
    lds r24,compact_probe_mode
    tst r24
    brne .Ldata
    call compact_pointer_run
    rjmp compact_probe_done
.Ldata:
    call compact_data_run
compact_probe_done:
    rjmp compact_probe_ready
.section .text.compact_pointer_run,"ax",@progbits
compact_pointer_run:
    clr r16
.Lflags:
    clr r17
.Loffset:
    mov r30,r17
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(compact_pointer_table))
    sbci r31,hi8(-(compact_pointer_table))
    lpm r24,Z+
    lpm r25,Z
    movw r30,r24
    icall
    tst r24
    brne .Lpointer_return
    inc r17
    brne .Loffset
    inc r16
    brne .Lflags
.Lpointer_return:
    ret
.section .progmem.compact_pointer_table,"a",@progbits
compact_pointer_table:
'''
    for offset in range(256): text += f'    .word pm(compact_pointer_case_{offset})\n'
    for offset in range(256):
        text += f'''.section .text.compact_pointer_case_{offset},"ax",@progbits
compact_pointer_case_{offset}:
    out _SFR_IO_ADDR(SREG),r16
    call spy_compact_zptr_{offset}
    in r18,_SFR_IO_ADDR(SREG)
    movw r20,r26
    out _SFR_IO_ADDR(SREG),r16
    movw r26,r14
    subi r26,lo8(-({offset}))
    sbci r27,hi8(-({offset}))
    in r19,_SFR_IO_ADDR(SREG)
    cp r18,r19
    brne .Lbad_{offset}
    cp r26,r20
    cpc r27,r21
    brne .Lbad_{offset}
    clr r24
    ret
.Lbad_{offset}:
    ldi r24,1
    ret
'''
    # All low/high operand bytes plus source RAM/mirror/I/O/ROM boundaries.
    addresses = sorted(set([(i * 73 % 256) * 256 + i for i in range(256)] +
        [1, 0x7f, 0xff, 0x100, 0x1ff, 0x200, 0x400, 0x47f, 0x480, 0x7a0,
         0x7bf, 0x7c0, 0x7ff, 0x800, 0x1fff, 0x2000, 0x3fff, 0x4000,
         0x4017, 0x7fff, 0x8000, 0xffff]))
    text += '''.section .text.compact_data_run,"ax",@progbits
compact_data_run:
'''
    for i, address in enumerate(addresses):
        for operation in ('read', 'write'):
            text += f'    call compact_{operation}_case_{i}\n    tst r24\n    breq .+2\n    ret\n'
    text += '    clr r24\n    ret\n'
    for i, address in enumerate(addresses):
        for operation in ('read', 'write'):
            seed = (i * 57 + 17) & 255
            expected = (address & 255) ^ (address >> 8) if operation == 'read' else seed
            status = 0x5a if operation == 'read' else 0xa9
            text += (f'.section .text.compact_{operation}_case_{i},"ax",@progbits\n'
                     f'compact_{operation}_case_{i}:\n'
                     f'    ldi r18,0xa6\n    ldi r19,0x39\n    ldi r20,{seed}\n'
                     f'    ldi r30,0x25\n    ldi r31,0x83\n'
                     f'    call spy_compact_data_{operation}\n    .word {address}\n')
            for register, value in ((24, expected), (25, status), (22, address & 255),
                                    (23, address >> 8), (18, 0xa6), (19, 0x39),
                                    (20, seed), (30, 0x25), (31, 0x83)):
                text += f'    cpi r{register},{value}\n    brne .Ldata_bad_{operation}_{i}\n'
            text += f'    clr r24\n    ret\n.Ldata_bad_{operation}_{i}:\n    ldi r24,2\n    ret\n'
    text += '''.section .text.compact_data_bad,"ax",@progbits
.Ldata_bad:
    ldi r24,2
    ret
.section .text.spy_data_read,"ax",@progbits
.global spy_data_read
spy_data_read:
    mov r24,r22
    eor r24,r23
    ldi r25,0x5a
    ret
.section .text.spy_data_write,"ax",@progbits
.global spy_data_write
spy_data_write:
    mov r24,r20
    ldi r25,0xa9
    ret
'''
    return text, addresses


def main(args):
    directory = ROOT / 'data/tests/compact-helpers'
    directory.mkdir(parents=True, exist_ok=True)
    text, addresses = fixture()
    source = directory / 'fixture.S'
    pointers = directory / 'pointers.S'
    write_if_changed(source, text)
    write_if_changed(pointers, pointer_helpers())
    sources = (str(source.relative_to(ROOT)), str(pointers.relative_to(ROOT)),
               'src/compact_native_helpers.S')
    elf, symbols = build(args, 'compact-helpers', sources, ('-Wl,--relax',))
    paths = (*sources, 'tools/check_compact_helpers.py', 'tools/generate_compact_native.py')
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in paths}
    bases = (0, 1, 0xff, 0x100, 0xd1c, 0xff00, 0xfff0, 0xffff)
    with WorkEmulator(args.emulator, elf.with_suffix('.uze'), directory / 'emulator') as emu:
        def stop(label):
            emu.command(f'RUN_TO {symbols[label] // 2}')
            emu.wait()
            assert emu.command('READ_REGS')['pc'] & 0x7fff == symbols[label] // 2
        stop('compact_probe_ready')
        # SREG.I is test data here. CUzeBox may supply boot-time timer masks;
        # suppress physical IRQs exactly as in the existing NMI CLI fixture.
        emu.command('WRITE_MEM IO 110 0 0 0')
        flash = emu.memory('FLASH', 0, 65536)
        emu.commands(['PROFILE CLEAR', 'PROFILE ON'])
        for index, base in enumerate(bases):
            write_memory(emu, 'SRAM', symbols['compact_probe_mode'] & 65535, b'\0')
            emu.commands([f'WRITE_REG R{r} {(r * 37 + index) & 255}'
                          for r in (*range(1, 14), 28, 29)] +
                         [f'WRITE_REG R14 {base & 255}', f'WRITE_REG R15 {base >> 8}'])
            before = emu.command('READ_REGS')
            stop('compact_probe_done')
            after = emu.command('READ_REGS')
            assert after['regs'][24] == 0, (base, after)
            for r in (*range(1, 16), 28, 29):
                assert before['regs'][r] == after['regs'][r], (base, 'ABI', r)
            stop('compact_probe_ready')
            print(f'PASS: all 256 offsets/SREG values at source base ${base:04X}', flush=True)
        write_memory(emu, 'SRAM', symbols['compact_probe_mode'] & 65535, b'\1')
        emu.command('WRITE_REG R1 0')
        stop('compact_probe_done')
        assert emu.command('READ_REGS')['regs'][24] == 0, 'Inline data helper contract'
        emu.command('PROFILE OFF')
        for offset in range(256):
            result = emu.command(f'READ_PROFILE {symbols[f"spy_compact_zptr_{offset}"] // 2} 1')
            assert result['samples'][0]['hits'] == len(bases) * 256
        for operation in ('read', 'write'):
            result = emu.command(f'READ_PROFILE {symbols[f"spy_compact_data_{operation}"] // 2} 1')
            assert result['samples'][0]['hits'] == len(addresses)
        assert emu.memory('FLASH', 0, 65536) == flash
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in paths}
    report = dict(passed=True, scope=__doc__, sources=hashes,
        rom_sha256=sha256(source_rom().read_bytes()).hexdigest(),
        pointer_comparisons=len(bases) * 256 * 256, bases=list(bases), sreg_values=256,
        inline_data_addresses=addresses, inline_data_calls=len(addresses) * 2,
        flash_unchanged=True, fixture_elf_sha256=sha256(elf.read_bytes()).hexdigest(),
        source_gameplay_verified=False, production_interrupt_placement_verified=False)
    write_if_changed(directory / 'report.json', json.dumps(report, indent=2) + '\n')
    print(f'PASS: {report["pointer_comparisons"]} pointer/SREG comparisons, '
          f'{report["inline_data_calls"]} inline-address calls', flush=True)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator', required=True)
    p.add_argument('--packrom', required=True)
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
