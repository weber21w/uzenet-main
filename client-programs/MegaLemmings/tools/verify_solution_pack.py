#!/usr/bin/env python3
from pathlib import Path
import struct,sys
p=Path(sys.argv[1] if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'default/MEGALEMM.DAT')
b=p.read_bytes()
assert b[:4]==b'UZLP' and struct.unpack_from('<H',b,4)[0]==15
hs,es,count=struct.unpack_from('<HHH',b,6)
assert hs==32 and es==258 and 470<=count<=610
single=count-1
off=struct.unpack_from('<I',b,20)[0]
assert 0<off<len(b) and b[off:off+4]==b'UZRS'
ver,hsize,esize,_=struct.unpack_from('<BBBB',b,off+4)
sc,desize,dataoff=struct.unpack_from('<HHI',b,off+8)
assert (ver,hsize,esize,sc,desize)==(1,16,4,single,4)
flags=[]; total=0; maxlen=0
for i in range(single):
    raw=struct.unpack_from('<H',b,hs+i*es+256)[0]
    rel,n=struct.unpack_from('<HH',b,off+16+i*4)
    has=bool(raw&0x8000)
    assert has==(n!=0), (i,has,n)
    if n:
        assert n%4==0 and n<=808
        st=off+dataoff+rel
        assert st+n<=len(b)
        assert b[st+n-4:st+n]==b'\xff\xff\xff\x00'
        flags.append(i); total+=n; maxlen=max(maxlen,n)
assert len(flags)==33, len(flags)
print(f'PASS: UZRS v1 solution pack: {len(flags)} verified WATCH levels, payload={total} bytes, max={maxlen}/808')
