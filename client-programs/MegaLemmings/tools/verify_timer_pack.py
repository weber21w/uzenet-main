#!/usr/bin/env python3
from pathlib import Path
import struct,sys
p=Path(sys.argv[1] if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'default/MEGALEMM.DAT')
b=p.read_bytes()
magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',b,0)
assert (magic,ver,hs,es,doff)==(b'UZLP',15,32,258,32)
assert 397<=count<=610 and dataoff==32+258*count
raw=[struct.unpack_from('<H',b,32+i*258+256)[0] for i in range(count)]
timers=[v&0x7fff for v in raw]
assert all(v==0 for v in timers[:-1]), 'current-Lix solo timer semantics changed'
assert timers[-1]==60, f'Invertislands timer={timers[-1]}'
print(f'PASS: optional UZLP timer metadata: {count-1} solo unlimited, Invertislands 60 seconds')
