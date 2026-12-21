#!/usr/bin/env python3
"""Apply small verified timing corrections to embedded UZRS proof streams."""
import argparse, json, struct
from pathlib import Path


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('dat',type=Path)
    ap.add_argument('adjustments',type=Path)
    a=ap.parse_args()
    b=bytearray(a.dat.read_bytes())
    if b[:4] != b'UZLP': raise SystemExit('not a UZLP pack')
    hdr,ent,count=struct.unpack_from('<HHH',b,6)
    single=count-1
    off=struct.unpack_from('<I',b,20)[0]
    if not off or b[off:off+4] != b'UZRS': raise SystemExit('UZRS tail missing')
    ver,hsize,esize,_=struct.unpack_from('<BBBB',b,off+4)
    sc,desize,dataoff=struct.unpack_from('<HHI',b,off+8)
    if (ver,hsize,esize,sc,desize)!=(1,16,4,single,4):
        raise SystemExit('unexpected UZRS layout')
    changed=0
    for rec in json.loads(a.adjustments.read_text()):
        level=int(rec['level']); event=int(rec['event_index'])
        if not 0 <= level < single: raise ValueError(f'bad level {level}')
        rel,n=struct.unpack_from('<HH',b,off+16+level*4)
        if not n or n%4: raise ValueError(f'level {level}: no valid proof stream')
        pos=off+dataoff+rel+event*4
        if pos+4>off+dataoff+rel+n: raise ValueError(f'level {level}: event {event} out of range')
        did=False
        if 'new_tick' in rec:
            expect=int(rec['expected_tick']); new=int(rec['new_tick'])
            old=struct.unpack_from('<H',b,pos)[0]
            if old!=expect: raise ValueError(f'level {level} event {event}: expected tick {expect}, found {old}')
            struct.pack_into('<H',b,pos,new)
            print(f'level {level} event {event}: tick {old} -> {new}')
            did=True
        if 'new_op' in rec:
            expect=int(rec['expected_op'],0) if isinstance(rec['expected_op'],str) else int(rec['expected_op'])
            new=int(rec['new_op'],0) if isinstance(rec['new_op'],str) else int(rec['new_op'])
            old=b[pos+2]
            if old!=expect: raise ValueError(f'level {level} event {event}: expected op 0x{expect:02x}, found 0x{old:02x}')
            b[pos+2]=new&0xff
            print(f'level {level} event {event}: op 0x{old:02x} -> 0x{new:02x}')
            did=True
        if not did: raise ValueError(f'level {level} event {event}: no requested change')
        changed+=1
    a.dat.write_bytes(b)
    print(f'PASS: applied {changed} UZRS proof timing adjustment(s)')

if __name__=='__main__': main()
