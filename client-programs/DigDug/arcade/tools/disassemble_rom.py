#!/usr/bin/env python3
"""Read-only disassembly of the supplied arcade CPU ROMs with host Z80Ex."""
from pathlib import Path
import ctypes as c
import sys
root=Path(__file__).resolve().parents[2]
prefix=root/'arcade/default/test_tools/unpack/usr'
lib=c.CDLL(str(prefix/'lib/x86_64-linux-gnu/libz80ex_dasm.so.1'))
callback=c.CFUNCTYPE(c.c_uint8,c.c_uint16,c.c_void_p)
cpu=int(sys.argv[1]);rom=b''.join((root/f'assets/arcade/dd1a.{n}').read_bytes() for n in (range(1,5) if cpu==0 else range(5,7)))
@callback
def read(address,user): return rom[address] if address<len(rom) else 255
lib.z80ex_dasm.argtypes=[c.c_char_p,c.c_int,c.c_uint,c.POINTER(c.c_int),c.POINTER(c.c_int),callback,c.c_uint16,c.c_void_p]
address=int(sys.argv[2],16);end=int(sys.argv[3],16)
while address<end:
    output=c.create_string_buffer(128);t=c.c_int();t2=c.c_int()
    length=lib.z80ex_dasm(output,128,0,c.byref(t),c.byref(t2),read,address,None)
    print(f'{address:04x}: {output.value.decode()}')
    address+=length
