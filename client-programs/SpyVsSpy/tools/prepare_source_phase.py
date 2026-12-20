#!/usr/bin/env python3
"""Pin and extract unchanged Mesen phase methods for a headless reference.

Graphics/audio/mapper callbacks are inert test stubs. The selected original
PPU frame/render-enable/NMI and CPU cycle/IRQ methods are compiled unchanged.
This is a phase reference, not a full PPU or hardware-capture reference.
"""
from hashlib import sha256
import json
from pathlib import Path
from urllib.request import urlopen
from rom import ROOT,write_if_changed

PIN='b9fa69ddc6d0a331fb103fdb5eef6904305703c2'
FILES={'NesPpu.cpp':'c71a58459a5e49ab1359f082bbc96e942f82da72a1f97dba7543ec163d36452f',
    'NesPpu.h':'669d57e8f0ea92a5021fc5b7599b5a145f2d8c9a58ae12987e54a4fc5bb1b69a',
    'NesCpu.cpp':'8880a333bf5cae15f08b666233f1a2b604e050fbfc1ef9388ccfeea9d510d552',
    'BaseNesPpu.cpp':'5acc80ec6af8a4c326dfdc4cdb37c2d3299c52f807c40d8a557d207f91d6f0d9'}


def method(text,signature):
    start=text.index(signature);brace=text.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]


def prepare():
    d=ROOT/'data/reference-source-phase';sources=d/'sources';sources.mkdir(parents=True,exist_ok=True)
    records={};chunks=[]
    expected=dict(FILES)
    for name,digest in expected.items():
        p=sources/name;url=f'https://raw.githubusercontent.com/SourMesen/Mesen2/{PIN}/Core/NES/{name}'
        if not p.exists():p.write_bytes(urlopen(url,timeout=20).read())
        assert sha256(p.read_bytes()).hexdigest()==digest,name
    selections={
        'NesPpu.cpp':['template<class T> void NesPpu<T>::'+x for x in (
            'Exec()','ProcessScanlineImpl()','ProcessScanlineFirstCycle()','UpdateState()',
            'BeginVBlank()','TriggerNmi()','SetControlRegister(uint8_t value)',
            'SetMaskRegister(uint8_t value)','UpdateStatusFlag()')],
        'NesPpu.h':['template<class T>\nvoid NesPpu<T>::Run(uint64_t runTo)'],
        'BaseNesPpu.cpp':['bool BaseNesPpu::IsRenderingEnabled()'],
        'NesCpu.cpp':['void NesCpu::StartCpuCycle(bool forRead)','void NesCpu::EndCpuCycle(bool forRead)','void NesCpu::IRQ()']}
    for name,signatures in selections.items():
        text=(sources/name).read_text()
        for signature in signatures:
            raw=method(text,signature);chunks.append(raw)
            records[signature]=dict(source=name,sha256=sha256(raw.encode()).hexdigest())
    write_if_changed(d/'methods.inc','\n\n'.join(chunks)+'\n')
    write_if_changed(d/'methods.json',json.dumps(dict(mesen_commit=PIN,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        sources={name:sha256((sources/name).read_bytes()).hexdigest() for name in selections},methods=records,
        generated_sha256=sha256((d/'methods.inc').read_bytes()).hexdigest(),scope=__doc__),indent=2)+'\n')
    return d


if __name__=='__main__':print(prepare())
