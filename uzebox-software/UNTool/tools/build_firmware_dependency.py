#!/usr/bin/env python3
from __future__ import annotations
import argparse, hashlib, struct, zlib
from pathlib import Path

HEADER=512
SLOT=4*1024*1024
DEP=HEADER+SLOT
MAGIC=b'UZFW2\0\0\0'


def build(factory: bytes, version: str='2.3.0.0', module: str='ESP-WROOM-02') -> bytes:
    if not factory or len(factory)>SLOT: raise SystemExit(f'ERROR: factory image must be 1..{SLOT} bytes')
    vb=version.encode('ascii'); mb=module.encode('ascii')
    if len(vb)>15 or len(mb)>31: raise SystemExit('ERROR: version/module label too long')
    h=bytearray(b'\xff'*HEADER); h[:8]=MAGIC
    struct.pack_into('<HHIII',h,8,2,HEADER,SLOT,len(factory),zlib.crc32(factory)&0xffffffff)
    h[24:56]=hashlib.sha256(factory).digest(); h[56:56+len(vb)]=vb; h[72:72+len(mb)]=mb
    return bytes(h)+factory+b'\xff'*(SLOT-len(factory))


def validate(data: bytes):
    if len(data)!=DEP or data[:8]!=MAGIC: raise SystemExit('ERROR: invalid UZFW2 dependency')
    fmt,hbytes,slot,n,crc=struct.unpack_from('<HHIII',data,8)
    if (fmt,hbytes,slot)!=(2,HEADER,SLOT) or not 1<=n<=SLOT: raise SystemExit('ERROR: invalid UZFW2 geometry')
    image=data[HEADER:HEADER+n]
    if (zlib.crc32(image)&0xffffffff)!=crc or hashlib.sha256(image).digest()!=data[24:56]: raise SystemExit('ERROR: UZFW2 checksum mismatch')
    if any(b!=0xff for b in data[HEADER+n:]): raise SystemExit('ERROR: UZFW2 slot padding is not FF')
    return n


def main():
    ap=argparse.ArgumentParser(description='Build fixed 4 MiB UZFW2 firmware dependency')
    ap.add_argument('factory',type=Path); ap.add_argument('output',type=Path)
    ap.add_argument('--version',default='2.3.0.0'); ap.add_argument('--module',default='ESP-WROOM-02')
    a=ap.parse_args(); factory=a.factory.read_bytes(); data=build(factory,a.version,a.module); validate(data)
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_bytes(data)
    print(f'wrote {a.output}: image={len(factory)} dependency={len(data)} slot={SLOT}')
if __name__=='__main__': main()
