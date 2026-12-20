#!/usr/bin/env python3
"""Reject linker-relaxable objects in the cycle-counted assembly path."""
import struct
import sys
for path in sys.argv[1:]:
    with open(path, 'rb') as source: header=source.read(52)
    if header[:5]!=b'\x7fELF\x01': raise SystemExit('Not an ELF32 object: '+path)
    flags=struct.unpack_from('<I' if header[5]==1 else '>I',header,0x24)[0]
    if flags&0x80: raise SystemExit('Cycle-counted assembly may be relaxed: '+path)
print(f'PASS {len(sys.argv)-1} assembly objects protected from linker relaxation')
