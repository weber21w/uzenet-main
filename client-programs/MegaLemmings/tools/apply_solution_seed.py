#!/usr/bin/env python3
"""Expand the verified Pass-69 UZRS proof block onto a larger level pack.

Passes 70/71 preserve all original Pass-69 solo selector indices, so the
existing verified WATCH streams can be copied byte-for-byte while the UZRS
directory grows for newly appended levels. New levels simply start with no
WATCH stream.
"""
from pathlib import Path
import argparse, struct

UZLP_ENTRY=258
UZLP_HEADER=32

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('dat',type=Path)
    ap.add_argument('--seed',type=Path,default=Path(__file__).with_name('MegaLemmings_pass69_verified.uzrs'))
    a=ap.parse_args()
    b=bytearray(a.dat.read_bytes())
    if b[:4]!=b'UZLP': raise SystemExit('not UZLP')
    ver,hs,es,count=struct.unpack_from('<HHHH',b,4)
    if (ver,hs,es)!=(15,UZLP_HEADER,UZLP_ENTRY) or count<2: raise SystemExit('unexpected UZLP layout')
    single=count-1
    old_off=struct.unpack_from('<I',b,20)[0]
    if old_off:
        if old_off>=len(b) or b[old_off:old_off+4]!=b'UZRS': raise SystemExit('bad existing UZRS offset')
        del b[old_off:]
    b[20:24]=b'\0\0\0\0'

    seed=a.seed.read_bytes()
    if seed[:4]!=b'UZRS' or len(seed)<16: raise SystemExit('bad UZRS seed')
    sver,shs,ses,_=struct.unpack_from('<BBBB',seed,4)
    seed_count,seed_desize,seed_dataoff=struct.unpack_from('<HHI',seed,8)
    if (sver,shs,ses,seed_desize)!=(1,16,4,4): raise SystemExit('unsupported UZRS seed')
    if seed_count>single: raise SystemExit(f'seed has {seed_count} levels but pack has only {single}')
    if seed_dataoff!=16+seed_count*4: raise SystemExit('bad seed data offset')

    streams={}; total=0; proofs=0
    for i in range(seed_count):
        rel,n=struct.unpack_from('<HH',seed,16+i*4)
        if not n: continue
        st=seed_dataoff+rel
        if st+n>len(seed): raise SystemExit(f'seed stream {i} out of bounds')
        payload=seed[st:st+n]
        if n%4 or payload[-4:]!=b'\xff\xff\xff\x00': raise SystemExit(f'seed stream {i} malformed')
        streams[i]=payload; total+=n; proofs+=1

    # Clear proof flags for the whole expanded catalogue, then mark copied ones.
    for i in range(single):
        pos=hs+i*es+256
        raw=struct.unpack_from('<H',b,pos)[0]&0x7fff
        if i in streams: raw|=0x8000
        struct.pack_into('<H',b,pos,raw)

    uzrs_off=len(b)
    dataoff=16+single*4
    header=b'UZRS'+bytes((1,16,4,0))+struct.pack('<HHI',single,4,dataoff)
    directory=bytearray(single*4); payload=bytearray()
    for i in range(single):
        st=streams.get(i)
        if st is None: continue
        rel=len(payload)
        if rel>0xffff or len(st)>0xffff: raise SystemExit('UZRS u16 directory overflow')
        struct.pack_into('<HH',directory,i*4,rel,len(st)); payload+=st
    struct.pack_into('<I',b,20,uzrs_off)
    b+=header+directory+payload
    a.dat.write_bytes(b)
    print(f'PASS: migrated {proofs} verified WATCH streams from {seed_count} to {single} solo levels; payload={total} bytes; offset={uzrs_off}; final={len(b)}')

if __name__=='__main__': main()
