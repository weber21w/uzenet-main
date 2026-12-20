#!/usr/bin/env python3
"""Archive the pinned primary DMA timing source, host analysis only."""
from hashlib import sha256
import json
import urllib.request
from prepare_apu_reference import COMMIT,prepare as prepare_apu
from rom import ROOT,write_if_changed

DMA_SOURCE='data/reference-nmi/sources/NesCpu.cpp'
DMA_SHA='8880a333bf5cae15f08b666233f1a2b604e050fbfc1ef9388ccfeea9d510d552'


def prepare():
    directory=ROOT/'data/reference-nmi';path=ROOT/DMA_SOURCE
    path.parent.mkdir(parents=True,exist_ok=True)
    url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/Core/NES/NesCpu.cpp'
    if not path.exists():path.write_bytes(urllib.request.urlopen(url).read())
    assert sha256(path.read_bytes()).hexdigest()==DMA_SHA,('Changed primary DMA source',path)
    license=(prepare_apu()/'Mesen-LICENSE').read_bytes()
    write_if_changed(path.with_name('Mesen-LICENSE'),license)
    write_if_changed(directory/'sources.json',json.dumps(dict(mesen_commit=COMMIT,sources={
        'NesCpu.cpp':dict(url=url,sha256=DMA_SHA),
        'Mesen-LICENSE':dict(url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{COMMIT}/LICENSE',sha256=sha256(license).hexdigest())}),indent=2)+'\n')
    return directory


if __name__=='__main__':prepare()
