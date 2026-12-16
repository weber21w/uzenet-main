"""Keep assembly CALL/JMP widths and cycles while relaxing generated C code.

For this <=60 KiB ATmega644 program, the high address bits of a long CALL/JMP
are zero. Relocate its second word with R_AVR_16_PM instead of R_AVR_CALL, so
the linker resolves the same target without shortening that instruction.
The CRT vectors must use this protection too. Never edit the installed CRT.
"""
import argparse
from pathlib import Path
import struct
import subprocess


def protect(data):
    raw=bytearray(data)
    assert raw[:7]==b'\x7fELF\x01\x01\x01','Expected little-endian ELF32'
    assert struct.unpack_from('<HH',raw,16)==(1,83),'Expected relocatable AVR object'
    shoff=struct.unpack_from('<I',raw,32)[0]
    size,count=struct.unpack_from('<HH',raw,46)
    assert size==40 and shoff+size*count<=len(raw)
    sections=[struct.unpack_from('<10I',raw,shoff+i*size) for i in range(count)]
    changed=0
    for section in sections:
        if section[1]!=4:continue # SHT_RELA, with explicit addends
        assert section[9]==12 and section[5]%12==0
        target=sections[section[7]]
        for at in range(section[4],section[4]+section[5],12):
            offset,info=struct.unpack_from('<II',raw,at)
            if info&255!=18:continue # R_AVR_CALL
            assert target[2]&4 and offset+4<=target[5]
            address=target[4]+offset
            opcode=struct.unpack_from('<H',raw,address)[0]
            assert opcode in (0x940c,0x940e),('Unexpected long branch',hex(opcode))
            struct.pack_into('<II',raw,at,offset+2,(info&~255)|5) # R_AVR_16_PM
            struct.pack_into('<H',raw,address+2,0)
            changed+=1
    return bytes(raw),changed


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('input',type=Path,nargs='?')
    p.add_argument('--output',type=Path)
    p.add_argument('--crt',action='store_true')
    p.add_argument('--compiler',default='avr-gcc')
    a=p.parse_args()
    if a.crt:
        assert a.output and not a.input,'CRT mode requires a separate --output'
        source=Path(subprocess.check_output([a.compiler,'-mmcu=atmega644','-print-file-name=crtatmega644.o'],text=True).strip())
    else:
        assert a.input;source=a.input
    destination=a.output or source
    assert not a.crt or destination.resolve()!=source.resolve()
    raw,changed=protect(source.read_bytes());destination.write_bytes(raw)
    print('Protected AVR fixed-cycle branches:',destination.name,changed)


if __name__=='__main__':main()
