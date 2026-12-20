#!/usr/bin/env python3
"""Prepare the fixed-size UNTestRig card image; reserve staging and journal."""
import argparse,hashlib,struct,zlib,shutil,subprocess,tempfile
from pathlib import Path
ACTIVE=61952
FIRMWARE=ACTIVE*2+512
FW_META=FIRMWARE+4*1024*1024
TOTAL=FW_META+512
def package(data):
    if len(data)<512 or data[:8]!=b'UZEBOX\x01\0': raise ValueError('invalid AVR UZE header')
    n=struct.unpack_from('<I',data,8)[0]
    if not 0<n<=61440 or len(data)!=512+n: raise ValueError('invalid base program size')
    if zlib.crc32(data[512:])!=struct.unpack_from('<I',data,0x14e)[0]: raise ValueError('invalid program CRC')
    if b'UZROMID1UNTEST00' not in data[512:]: raise ValueError('missing UNTestRig target identity')
    data=bytearray(data.ljust(TOTAL,b'\xff'))
    struct.pack_into('<I',data,0x195,TOTAL-ACTIVE)
    return bytes(data)
def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('input',type=Path);ap.add_argument('output',type=Path);ap.add_argument('--packrom',type=Path);ap.add_argument('--info',type=Path);a=ap.parse_args()
    if bool(a.packrom)!=bool(a.info):ap.error('--packrom and --info must be supplied together')
    if a.output.exists():
        with a.output.open('rb') as f:
            for offset in (ACTIVE*2,FW_META):
                f.seek(offset);journal=f.read(512)
                if journal and journal!=b'\xff'*512: ap.error('update/firmware journal present; finish hardware recovery first')
    try:
        if a.packrom:
            # Short relative names also avoid packrom's legacy filename limits.
            packrom=a.packrom.resolve()
            with tempfile.TemporaryDirectory(prefix='untestrig-packrom-') as tmp:
                root=Path(tmp)
                shutil.copyfile(a.input,root/'program.hex')
                (root/'staging.bin').write_bytes(b'\xff'*(TOTAL-ACTIVE))
                properties='\n'.join(line for line in a.info.read_text().splitlines()
                    if not line.strip().startswith('dependency='))
                (root/'info.properties').write_text(properties+'\ndependency=staging.bin\n')
                subprocess.run([str(packrom),'program.hex','packed.UZE','info.properties'],cwd=root,check=True)
                data=(root/'packed.UZE').read_bytes()
            n=struct.unpack_from('<I',data,8)[0]
            if data!=package(data[:512+n]):raise ValueError('packrom dependency layout differs from reserved staging layout')
        else:
            data=package(a.input.read_bytes())
    except ValueError as e: ap.error(str(e))
    a.output.write_bytes(data)
    a.output.with_name('SHA256SUMS.txt').write_text(f'{hashlib.sha256(data).hexdigest()}  {a.output.name}\n',encoding='ascii')
    print(f'{a.output}: {len(data)} bytes; active={ACTIVE}, staging={ACTIVE}, journal={ACTIVE*2}')
if __name__=='__main__': main()
