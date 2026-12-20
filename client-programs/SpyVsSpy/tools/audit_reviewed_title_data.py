#!/usr/bin/env python3
"""Validate reviewed title/intro data against ROM consumers and extraction reads.

This is code/data classification evidence, not gameplay or intro integration.
Unreferenced bytes outside these regions remain unresolved.
"""
from hashlib import sha256
import json
from pathlib import Path
from types import SimpleNamespace
from rom import ROOT,Rom,source_rom,write_if_changed
from title_assets import decode_title


def main():
    rom = Rom.read(source_rom())
    reads = set()
    class TrackedPrg:
        def __getitem__(self,index):
            assert isinstance(index,int)
            reads.add(0x8000+index)
            return rom.prg[index]
    decode_title(SimpleNamespace(prg=TrackedPrg(),chr=rom.chr))
    spans = ((0xd68f,0xd708),(0xd733,0xd758),(0xd79e,0xd8bf))
    for start,end in spans:
        assert set(range(start,end)) <= reads, ('Title extractor did not consume every byte',start)
    # $D8BF loads each pointer into $6F/$70, and service $0E reads through $80.
    pointers = (0xd992,0xd99d,0xd9aa)
    for pointer,end in zip(pointers,(*pointers[1:],0xd9c2)):
        text = rom.prg[pointer-0x8000:end-0x8000]
        assert text[-1] == 0x80 and 0x80 not in text[:-1]
    for pc,pointer in zip((0xd8f6,0xd90f,0xd928),pointers):
        expected = bytes((0xa9,pointer >> 8,0x85,0x70,0xa9,pointer & 255,0x85,0x6f))
        assert rom.prg[pc-0x8000:pc-0x8000+8] == expected
    # $DA5C initializes Y=0 and increments it at most twice before both reads.
    assert rom.prg[0x5a5c:0x5a6e] == bytes.fromhex('a0 00 b5 1e c9 40 30 06 c8 c9 90 30 01 c8 18 79 a6 da')
    assert rom.prg[0x5a70:0x5a76] == bytes.fromhex('b5 1f 18 79 a9 da')
    spans += ((0xd992,0xd9c2),(0xdaa6,0xdaac))
    regions = json.loads((ROOT/'analysis/data_regions.json').read_text())
    checked = []
    for start,end in spans:
        region, = [r for r in regions if int(r['start'],16) == start and int(r['end_exclusive'],16) == end]
        raw = rom.prg[start-0x8000:end-0x8000]
        assert sha256(raw).hexdigest() == region['sha256']
        checked.append(dict(start=start,end_exclusive=end,bytes=len(raw),name=region['name'],sha256=region['sha256']))
    paths = ('analysis/data_regions.json','tools/audit_reviewed_title_data.py','tools/title_assets.py','tools/rom.py')
    report = dict(passed=True,scope=__doc__,rom_sha256=rom.digest,reviewed_bytes=sum(r['bytes'] for r in checked),
        title_extractor_bytes=447,intro_string_bytes=48,boundary_offset_bytes=6,regions=checked,
        sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in paths})
    assert report['reviewed_bytes'] == 501
    write_if_changed(ROOT/'data/analysis/reviewed-title-data.json',json.dumps(report,indent=2)+'\n')
    print('PASS: 501 title/intro/boundary data bytes have source-consumer evidence; unreferenced bytes remain unresolved')


if __name__ == '__main__':
    main()
