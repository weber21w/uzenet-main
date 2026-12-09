#!/usr/bin/env python3
from __future__ import annotations
import hashlib, json, struct, subprocess, tempfile, zipfile, zlib
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
TOOL=ROOT/'uzenet-firmware.py'
MANIFEST=ROOT/'approved.json'
HEADER=512; SLOT=4*1024*1024; DEP=HEADER+SLOT; TOTAL=2*(61952+DEP)+512

with tempfile.TemporaryDirectory(prefix='uzenet-firmware-test-') as td:
    t=Path(td); root=t/'cache'; archive=t/'release.zip'
    factory=(b'ESPAT23-TEST'+bytes(range(256))*1600)[:390000]
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('ESP-WROOM-02-AT-V2.3.0.0/factory/factory_WROOM-02.bin',factory)
    cmd=['python3',str(TOOL),'--manifest',str(MANIFEST),'--root',str(root),'sync','--archive',str(archive)]
    first=json.loads(subprocess.check_output(cmd,text=True)); assert not first['cached']
    dep=Path(first['path']); assert dep.stat().st_size==DEP and first['uze_total_bytes']==TOTAL
    data=dep.read_bytes(); assert data[:8]==b'UZFW2\0\0\0'
    fmt,hbytes,slot,image_len,crc=struct.unpack_from('<HHIII',data,8)
    assert (fmt,hbytes,slot,image_len)==(2,HEADER,SLOT,len(factory))
    assert crc==(zlib.crc32(factory)&0xffffffff)
    assert data[24:56]==hashlib.sha256(factory).digest()
    assert data[HEADER:HEADER+len(factory)]==factory
    assert set(data[HEADER+len(factory):])=={0xff}
    second=json.loads(subprocess.check_output(cmd,text=True)); assert second['cached']
    status=json.loads(subprocess.check_output(['python3',str(TOOL),'--manifest',str(MANIFEST),'--root',str(root),'status'],text=True))
    assert status['image_sha256']==hashlib.sha256(factory).hexdigest()
    # Corrupt padding; status must reject it and a non-forced sync must self-heal.
    with dep.open('r+b') as f: f.seek(-1,2); f.write(b'\x00')
    bad=subprocess.run(['python3',str(TOOL),'--manifest',str(MANIFEST),'--root',str(root),'status'],text=True,capture_output=True)
    assert bad.returncode!=0 and 'padd' in bad.stderr.lower()
    healed=json.loads(subprocess.check_output(cmd,text=True)); assert not healed['cached']
    assert dep.stat().st_size==DEP
print('PASS: approved ESP-AT cache download/build, fixed 4 MiB UZFW2 slot, validation, and self-heal')
