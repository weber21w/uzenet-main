from pathlib import Path
import struct
import subprocess
import zlib
for line in subprocess.check_output(['avr-size','-A','build/demo.elf'],text=True).splitlines():
    fields=line.split()
    if fields and fields[0]=='.data': assert int(fields[1])==0
    if fields and fields[0]=='.bss': assert int(fields[1])<=3400
program=Path('build/demo.bin').read_bytes()
assert len(program)<61440
header=bytearray(512)
header[:6]=b'UZEBOX';header[6]=1
struct.pack_into('<I',header,8,len(program))
struct.pack_into('<H',header,12,2026)
header[14:46]=b'BL6 Progress Texture Preview'.ljust(32,b'\0')
header[46:78]=b'Uzenet'.ljust(32,b'\0')
_ic=(Path(__file__).resolve().parent/'icon.raw').read_bytes()
header[78:334]=bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
struct.pack_into('<I',header,0x14E,zlib.crc32(program))
header[0x153:0x193]=b'Experimental bar preview. A:style B:height L/R:position'.ljust(64,b'\0')
Path('build/BARDEMO.UZE').write_bytes(header+program)
print(f'BARDEMO.UZE: {len(program)} program bytes; native preview, no flashing')
