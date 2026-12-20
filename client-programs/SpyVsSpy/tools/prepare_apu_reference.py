#!/usr/bin/env python3
"""Fetch hash-pinned host-only Mesen APU reference headers; never a runtime dependency."""
from hashlib import sha256
import json
from pathlib import Path
import urllib.request
from rom import ROOT,write_if_changed

COMMIT='b9fa69ddc6d0a331fb103fdb5eef6904305703c2'
FILES={'ApuFrameCounter.h':('Core/NES/APU/ApuFrameCounter.h','fc428119e621cf18130f1ad29b5c5f8be8d07993cd3508407cb7f81837d72500'),
       'ApuLengthCounter.h':('Core/NES/APU/ApuLengthCounter.h','659ba8bc017265d0abfd5f685b61e1937dbfc60ee084de55a83a325520a5b0bb')}


def prepare():
    directory=ROOT/'data/reference-apu/sources';directory.mkdir(parents=True,exist_ok=True)
    sources={}
    for name,(remote,digest) in FILES.items():
        url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/{remote}'
        p=directory/name
        if not p.exists():p.write_bytes(urllib.request.urlopen(url).read())
        assert sha256(p.read_bytes()).hexdigest()==digest,('Changed primary reference',p)
        sources[name]={'url':url,'sha256':digest}
    license=directory/'Mesen-LICENSE'
    if not license.exists():license.write_bytes(urllib.request.urlopen(f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/LICENSE').read())
    sources['Mesen-LICENSE']={'url':f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/LICENSE','sha256':sha256(license.read_bytes()).hexdigest()}
    write_if_changed(ROOT/'data/reference-apu/sources.json',json.dumps({'mesen_commit':COMMIT,'sources':sources},indent=2)+'\n')
    return directory


if __name__=='__main__':prepare()
