"""Verify the actual AVR helper's code bytes and all published bundle records."""
from pathlib import Path
import argparse,subprocess,tempfile,struct,zlib
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('bundles',nargs='*',type=Path);args=p.parse_args()
fast=bytes.fromhex('04c0554358450100feff');normal=bytes.fromhex('04c0554358450000ffff')
with tempfile.TemporaryDirectory() as temp:
    d=Path(temp)
    (d/'probe.c').write_text('#include "emulator_hints.h"\nvoid probe(void){EmulatorHint(EMU_HINT_SPEED,1);EmulatorHint(EMU_HINT_SPEED,0);}\n')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-nostdlib','-Wl,-e,probe','-I'+str(R),str(d/'probe.c'),'-o',str(d/'probe.elf')],check=True)
    subprocess.run(['avr-objcopy','-O','binary','-j','.text',str(d/'probe.elf'),str(d/'probe.bin')],check=True)
    assert (d/'probe.bin').read_bytes()==fast+normal+bytes.fromhex('0895')
print('PASS: exact two-cycle RJMP hints, ten bytes each, followed by RET')
for path in args.bundles:
    blob=path.read_bytes();stride=61952
    for record in range(30):
        b=blob[record*stride:(record+1)*stride]
        assert b[:6]==b'UZEBOX'
        n=struct.unpack_from('<I',b,8)[0];program=b[512:512+n]
        assert 0<n<=61440 and fast in program and normal in program,(path,record)
        assert zlib.crc32(program)==struct.unpack_from('<I',b,0x14e)[0]
    assert struct.unpack_from('<I',blob,0x195)[0]==len(blob)-stride
    print(f'PASS: {path.name}: BASE + all 29 maps contain fast/normal markers; sizes and CRCs valid')
