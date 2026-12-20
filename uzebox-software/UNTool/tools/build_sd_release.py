#!/usr/bin/env python3
from __future__ import annotations
import argparse, hashlib, shutil, struct
from pathlib import Path

HEADER=512
PROGRAM=61440
BASE=HEADER+PROGRAM
DEP_HEADER=512
FW_SLOT=4*1024*1024
DEP_BYTES=DEP_HEADER+FW_SLOT
TOTAL=BASE+DEP_BYTES
DEP_LEN_OFF=0x195
MAGIC=b'UZFW2\0\0\0'

def die(msg): raise SystemExit('ERROR: '+msg)
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def validate_ca(path:Path):
    b=path.read_bytes()
    if len(b)<32 or b[:2]!=b'\xf1\xf1': die('UZCA.BIN is not an ESP-AT PKI image')

def validate_dep(path:Path):
    b=path.read_bytes()
    if len(b)!=DEP_BYTES or b[:8]!=MAGIC: die(f'firmware dependency must be a {DEP_BYTES}-byte UZFW2 image')
    fmt,hbytes,slot,n=struct.unpack_from('<HHII',b,8)
    if (fmt,hbytes,slot)!=(2,DEP_HEADER,FW_SLOT) or not 1<=n<=FW_SLOT: die('invalid UZFW2 firmware geometry')
    return b

def pack_uze(uze:Path,dep:bytes,out:Path):
    b=bytearray(uze.read_bytes())
    if len(b)<HEADER or len(b)>BASE or b[:6]!=b'UZEBOX': die('invalid UN_TOOL.UZE')
    prog=struct.unpack_from('<I',b,8)[0]
    if not 1<=prog<=PROGRAM or len(b)<HEADER+prog: die('invalid UN_TOOL.UZE program size')
    if any(x!=0xff for x in b[HEADER+prog:]): die('base UN_TOOL.UZE has non-FF tail data')
    struct.pack_into('<I',b,DEP_LEN_OFF,DEP_BYTES)
    if len(b)<BASE: b.extend(b'\xff'*(BASE-len(b)))
    b.extend(dep)
    if len(b)!=TOTAL: die('internal fixed-size packaging error')
    out.write_bytes(b)

def main():
    ap=argparse.ArgumentParser(description='Build self-contained UNTool SD release with fixed embedded ESP-AT firmware slot')
    ap.add_argument('--uze',required=True); ap.add_argument('--ca',required=True); ap.add_argument('--firmware-dependency',required=True); ap.add_argument('--output',required=True)
    a=ap.parse_args(); uze=Path(a.uze); ca=Path(a.ca); dep=Path(a.firmware_dependency); out=Path(a.output)
    if not uze.is_file(): die('UN_TOOL.UZE missing')
    if not ca.is_file(): die('UZCA.BIN missing')
    if not dep.is_file(): die('UZFW2 firmware dependency missing')
    validate_ca(ca); dep_data=validate_dep(dep)
    if out.exists(): shutil.rmtree(out)
    out.mkdir(parents=True)
    packed=out/'UN_TOOL.UZE'; pack_uze(uze,dep_data,packed)
    shutil.copy2(ca,out/'UZCA.BIN')
    sums=[]
    for p in (packed,out/'UZCA.BIN'): sums.append(f'{sha(p)}  {p.relative_to(out).as_posix()}')
    (out/'SHA256SUMS.txt').write_text('\n'.join(sums)+'\n',encoding='ascii')
    print(f'Built {out}: UN_TOOL.UZE={packed.stat().st_size} bytes; embedded firmware dependency={DEP_BYTES} bytes')
if __name__=='__main__': main()
