#!/usr/bin/env python3
"""Verify Pass 47's camera-local animated-hazard run-cache budget."""
from pathlib import Path
import struct, sys
import numpy as np

MAX_RUNS=609
SCREEN_H=64
RAW_TRIGGER_BYTES=30400
RAW_STREAM_BYTES=30656


def fail(msg):
    raise SystemExit('FAIL: '+msg)


def unpackbits(blob,total):
    out=bytearray(); i=0
    while len(out)<total:
        if i>=len(blob): fail('truncated packed stream')
        c=blob[i]; i+=1
        if c<128:
            n=c+1
            if i+n>len(blob): fail('truncated literal')
            out+=blob[i:i+n]; i+=n
        else:
            n=c-127
            if i>=len(blob): fail('truncated repeat')
            out+=bytes((blob[i],))*n; i+=1
    return bytes(out[:total])


def hazard_plane(raw,w,h):
    # Trigger storage is [tileY][tileX][row][two 4-pixel bytes]. Vectorize the
    # 2bpp unpack so this remains cheap enough for every normal host test run.
    b=np.frombuffer(raw,dtype=np.uint8).reshape(25,76,8,2)
    shifts=np.asarray((6,4,2,0),dtype=np.uint8)
    px=((b[...,None]>>shifts)&3).transpose(0,2,1,3,4).reshape(200,608)
    a=px[:h,:w].copy()
    a[a==3]=0
    return a


def main():
    path=Path(sys.argv[1] if len(sys.argv)>1 else 'default/MEGALEMM.DAT')
    d=path.read_bytes()
    if len(d)<32: fail('short data')
    magic,ver,hs,es,count,_,_=struct.unpack_from('<4sHHHHII',d,0)
    if (magic,ver,hs,es)!=(b'UZLP',15,32,258): fail(f'expected UZLP v15/32/258, got {magic!r}/v{ver}/{hs}/{es}')
    hazard_levels=0; worst=(0,''); torus_worst=(0,'')
    for idx in range(count):
        e=hs+idx*es
        title=d[e:e+40].split(b'\0',1)[0].decode('ascii','replace')
        w=struct.unpack_from('<H',d,e+56)[0]
        h=d[e+58] | (d[e+111]<<8)
        flags=d[e+72]
        off,ln=struct.unpack_from('<II',d,e+136)
        if off+ln>len(d): fail(f'{idx} trigger stream bounds')
        raw=unpackbits(d[off:off+ln],RAW_STREAM_BYTES)[:RAW_TRIGGER_BYTES]
        a=hazard_plane(raw,w,h)
        pixels=int(np.count_nonzero(a))
        starts=(a!=0)
        if w>1: starts[:,1:] &= (a[:,1:]!=a[:,:-1])
        runs=int(np.count_nonzero(starts))
        if pixels:
            hazard_levels+=1
            worst=max(worst,(runs,title))
            if flags&2: # horizontal torus can split at most one run per visible row
                torus_worst=max(torus_worst,(runs+SCREEN_H,title))
                if runs+SCREEN_H>MAX_RUNS: fail(f'{title}: torus conservative visible-run bound {runs+SCREEN_H}>{MAX_RUNS}')
            elif runs>MAX_RUNS:
                fail(f'{title}: full-world runs {runs}>{MAX_RUNS}')
    print(f'PASS: Pass 47 hazard cache {MAX_RUNS} runs; {hazard_levels} hazard levels; '
          f'worst full-world={worst[0]} ({worst[1]}); worst torus visible bound={torus_worst[0]} ({torus_worst[1]})')


if __name__=='__main__': main()
