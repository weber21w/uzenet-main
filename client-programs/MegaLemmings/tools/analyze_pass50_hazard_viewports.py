#!/usr/bin/env python3
"""Exhaustively find the largest visible hazard-run list in the UZLP v15 pack."""
from pathlib import Path
import struct, sys
import numpy as np
from verify_pass47_hazard_anim import unpackbits,hazard_plane,RAW_STREAM_BYTES,RAW_TRIGGER_BYTES

CAP=497
SW,SH=96,64

def fail(s): raise SystemExit('FAIL: '+s)

def main():
    path=Path(sys.argv[1] if len(sys.argv)>1 else 'default/MEGALEMM.DAT')
    d=path.read_bytes(); magic,ver,hs,es,count,_,_=struct.unpack_from('<4sHHHHII',d,0)
    if (magic,ver,hs,es)!=(b'UZLP',15,32,258): fail('expected UZLP v15/32/258')
    worst=(0,'',0,0)
    for idx in range(count):
        e=hs+idx*es
        title=d[e:e+40].split(b'\0',1)[0].decode('ascii','replace')
        w=struct.unpack_from('<H',d,e+56)[0]; h=d[e+58] | (d[e+111]<<8); flags=d[e+72]
        off,ln=struct.unpack_from('<II',d,e+136)
        a=hazard_plane(unpackbits(d[off:off+ln],RAW_STREAM_BYTES)[:RAW_TRIGGER_BYTES],w,h)
        if not np.any(a): continue
        wrapx=bool(flags&2); wrapy=bool(flags&4)
        xs=np.arange(0,w if wrapx else max(1,w-SW+1),2,dtype=np.int32)
        ys=np.arange(0,h if wrapy else max(1,h-SH+1),dtype=np.int32)
        aa=a
        if wrapx: aa=np.tile(aa,(1,(SW+w-1)//w+1))
        if wrapy: aa=np.tile(aa,((SH+h-1)//h+1,1))
        nz=aa!=0
        starts=np.zeros_like(nz,dtype=np.int16)
        starts[:,1:]=((aa[:,1:]!=aa[:,:-1]) & nz[:,1:])
        pref=np.pad(np.cumsum(starts,axis=1,dtype=np.int16),((0,0),(1,0)))
        rc=np.empty((aa.shape[0],len(xs)),dtype=np.int16)
        for j,x in enumerate(xs):
            rc[:,j]=nz[:,x].astype(np.int16)+(pref[:,x+SW]-pref[:,x+1])
        vp=np.pad(np.cumsum(rc,axis=0,dtype=np.int32),((1,0),(0,0)))
        vals=vp[ys+SH]-vp[ys]
        k=np.unravel_index(np.argmax(vals),vals.shape); m=int(vals[k])
        if m>worst[0]: worst=(m,title,int(xs[k[1]]),int(ys[k[0]]))
    if worst[0]>CAP: fail(f'visible run maximum {worst[0]} exceeds {CAP}')
    print(f'PASS: exact visible hazard-run maximum {worst[0]}/{CAP}: {worst[1]} at camera ({worst[2]},{worst[3]})')

if __name__=='__main__': main()
