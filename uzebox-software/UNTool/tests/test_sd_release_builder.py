#!/usr/bin/env python3
from __future__ import annotations
import hashlib, struct, subprocess, tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
BASE=61952; DEP=512+4*1024*1024; TOTAL=BASE+DEP
with tempfile.TemporaryDirectory(prefix='UNTool-sd-release-') as td:
    t=Path(td); factory=t/'factory_WROOM-02.bin'; dep=t/'ESPAT23.DEP'; out=t/'out'
    factory.write_bytes((b'ESPAT23'+bytes(range(256))*1500)[:330000])
    subprocess.run(['python3',str(ROOT/'tools/build_firmware_dependency.py'),str(factory),str(dep)],check=True,capture_output=True,text=True)
    uze=t/'UN_TOOL.UZE'; h=bytearray(512);h[:6]=b'UZEBOX';prog=b'UZROMID1UNTOOL00'+(2).to_bytes(4,'little')+b'payload';struct.pack_into('<I',h,8,len(prog));uze.write_bytes(h+prog)
    ca=t/'UZCA.BIN';ca.write_bytes(b'\xf1\xf1'+b'\0'*62)
    cmd=['python3',str(ROOT/'tools/build_sd_release.py'),'--uze',str(uze),'--ca',str(ca),'--firmware-dependency',str(dep),'--output',str(out)]
    subprocess.run(cmd,check=True,capture_output=True,text=True)
    packed=(out/'UN_TOOL.UZE').read_bytes(); assert len(packed)==TOTAL
    assert int.from_bytes(packed[0x195:0x199],'little')==DEP
    assert packed[BASE:BASE+8]==b'UZFW2\0\0\0'
    assert packed[BASE+512:BASE+512+factory.stat().st_size]==factory.read_bytes()
    assert (out/'UZCA.BIN').read_bytes()==ca.read_bytes()
    sums=(out/'SHA256SUMS.txt').read_text(); assert hashlib.sha256(packed).hexdigest() in sums and 'UZCA.BIN' in sums
    bad=bytearray(dep.read_bytes());bad[-1]=0;baddep=t/'bad.dep';baddep.write_bytes(bad)
    # Geometry remains valid here; dependency builder itself owns strict FF padding validation.
    dep.unlink(); failed=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);assert failed.returncode!=0 and 'missing' in failed.stdout.lower()
print('PASS: UNTool self-contained fixed-size UZE release with 4 MiB embedded firmware slot')
