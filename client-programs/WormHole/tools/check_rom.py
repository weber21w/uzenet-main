#!/usr/bin/env python3
"""Reject oversized flash images and verify the one-file packrom contract."""
import pathlib
import struct
import subprocess
import sys
import zlib

rom = pathlib.Path(sys.argv[1]).read_bytes()
assert rom[:6] == b'UZEBOX', 'invalid UZE header'
program_size = struct.unpack_from('<I', rom, 8)[0]
dependency_size = struct.unpack_from('<I', rom, 0x195)[0]
assert 0 < program_size <= 61440, 'program overlaps the Uzebox bootloader'
assert dependency_size > 0, 'missing embedded data payload'
assert rom[0x199] == 2, 'UZE must advertise the required 128 KiB SPI RAM'
assert rom[512+61440:] == (pathlib.Path(__file__).resolve().parents[1]/'assets/payload.bin').read_bytes(), 'embedded payload differs from build asset'
assert len(rom) == 512 + 61440 + dependency_size, 'incorrect padding or dependency length'
assert rom[512+program_size:512+61440] == b'\xff' * (61440-program_size), 'invalid padding'
# packrom stores the CRC of the program, excluding padding and dependency.
assert struct.unpack_from('<I', rom, 0x14e)[0] == zlib.crc32(rom[512:512+program_size]), 'program CRC mismatch'
sections = subprocess.check_output(['avr-size', '-A', sys.argv[2]], text=True)
flash = sum(int(line.split()[1]) for line in sections.splitlines()
            if line.split() and line.split()[0] in ('.text', '.data', '.bootloader'))
assert flash <= 61440, f'{flash} ELF flash bytes overlap the bootloader; packrom may truncate oversized input'
assert flash == program_size, 'packrom truncated the linked program'
ram = sum(int(line.split()[1]) for line in sections.splitlines()
          if line.split() and line.split()[0] in ('.data', '.bss', '.noinit'))
assert ram <= 2688, f'{ram} bytes static SRAM leaves insufficient stack space'
print(f'PASS: {program_size}/61440 flash bytes, {ram}/4096 static SRAM bytes; padded UZE with {dependency_size} embedded payload bytes')
