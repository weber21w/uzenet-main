#!/usr/bin/env python3
import struct
import subprocess
import sys
from pathlib import Path
rom = Path(sys.argv[1]).read_bytes()
payload = (Path(__file__).resolve().parents[1] / 'data/payload.bin').read_bytes()
assert rom[:6] == b'UZEBOX', 'bad UZE header'
assert struct.unpack_from('<I', rom, 405)[0] == len(payload), 'missing dependency'
assert rom[512+61440:] == payload, 'asset capsule not appended at padded offset'
assert len(rom) == 512+61440+len(payload)
sections = subprocess.check_output(['avr-size', '-A', sys.argv[2]], text=True)
sizes = {line.split()[0]: int(line.split()[1]) for line in sections.splitlines() if line.startswith('.')}
flash = sum(sizes.get(s, 0) for s in ('.text', '.data'))
ram = sum(sizes.get(s, 0) for s in ('.data', '.bss', '.noinit'))
assert flash <= 61440, 'application overlaps bootloader'
assert ram <= 3840, 'less than 256 bytes reserved for stack'
print('Verified single padded UZE: %d bytes; flash %d/61440; SRAM %d/4096 (%d for stack)' % (len(rom), flash, ram, 4096-ram))
