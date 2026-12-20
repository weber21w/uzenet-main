#!/usr/bin/env python3
"""Original source-loop edge cases for native OAM/attribute routines and caches."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import check_timed_native as harness
from timed_services_vectors import cases as service_cases
from rom import ROOT,write_if_changed


def vectors(rom):
    base=next(service_cases(rom));rng=random.Random(0x9425917a);rows=[]
    phases=((0,0,0),(0,338,3),(238,338,0),(240,338,0),(241,0,3))
    for index in (0,1,7,8,31,56,63,64,255):
        for address in (0x23c0+index,0x23bf+index,0x3f00):
            for phase in phases:
                state=bytearray(base['before']);state[7]=0
                video=bytearray(rng.randbytes(2048)+bytes(32)+bytes([0x1e])+int(address&0x3fff).to_bytes(2,'little')+bytes(257))
                # Include a wholly unchanged attribute buffer to qualify no-write retention.
                if index<64 and address==0x23c0+index:
                    video[0x3c0:0x400]=state[0x120:0x160]
                rows.append(dict(base,name=f'native-attribute-{index}-{address:04x}-{phase[0]}-{phase[1]}',entry=0x9425,x=index,before=bytes(state),video=bytes(video),phase=phase))
    for counter in (0,1,63,64,255):
        for low in (0,252,253,254,255):
            state=bytearray(base['before']);state[7]=0;state[0x7b]=counter;state[0x7f:0x81]=bytes([low,0x80]);state[0x7c:0x7e]=bytes([255,0])
            rows.append(dict(base,name=f'native-oam-{counter}-{low}',entry=0x917a,before=bytes(state),phase=(0,0,3)))
    return rows


def main(a):
    harness.cases=lambda rom,suite:vectors(rom)
    a.suite='native-edges';a.limit=None;a.match=None
    harness.main(a)
    d=ROOT/'data/tests/timed-native';p=d/'native-edges.json';r=json.loads(p.read_text())
    r['sources'][str(Path(__file__).resolve())]=sha256(Path(__file__).read_bytes()).hexdigest()
    r['vector_factory_sha256']=sha256(Path(__file__).read_bytes()).hexdigest()
    assert r['native_routine_hits']['spy_native_oam_taken'] and r['native_routine_hits']['spy_native_ppu_taken']
    write_if_changed(p,json.dumps(r,indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('emulator','kernel','packrom'):p.add_argument('--'+n,required=True)
    p.add_argument('--avr-prefix',default='avr-');p.add_argument('--py65-path');main(p.parse_args())
