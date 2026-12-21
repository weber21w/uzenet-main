#!/usr/bin/env python3
"""Order a freshly rebuilt solo UZLP pack by a previous pack's solo source IDs.

All source IDs present in the previous pack keep their selector positions. Newly
compatible source IDs are appended in source-index order. Stream payloads come
from the fresh pack, which is required when the storage-canvas format changes.
"""
from pathlib import Path
import argparse,struct
HEADER=32; ENTRY=144; LINK=0xffff

def read(path):
 b=path.read_bytes(); magic,ver,hs,es,count,doff,dataoff,_=struct.unpack_from('<4sHHHHII12s',b,0)
 if (magic,ver,hs,es,doff)!=(b'UZLP',7,32,144,32): raise SystemExit(f'{path}: expected UZLP v7')
 rows=[]
 for i in range(count):
  e=bytearray(b[HEADER+i*ENTRY:HEADER+(i+1)*ENTRY]); src=struct.unpack_from('<H',e,106)[0]
  streams=[]
  for s in range(4):
   off,ln=struct.unpack_from('<II',e,112+s*8); streams.append(bytes(b[off:off+ln]))
  rows.append((src,e,streams))
 return rows

def main():
 ap=argparse.ArgumentParser(); ap.add_argument('previous',type=Path); ap.add_argument('fresh',type=Path); ap.add_argument('output',type=Path); a=ap.parse_args()
 prev=[r[0] for r in read(a.previous) if r[0]!=LINK]
 fresh=read(a.fresh); by={r[0]:r for r in fresh if r[0]!=LINK}
 missing=[s for s in prev if s not in by]
 if missing: raise SystemExit(f'previous accepted sources no longer fit: {missing[:10]}')
 additions=sorted(s for s in by if s not in set(prev))
 order=prev+additions; count=len(order); dataoff=HEADER+ENTRY*count; cursor=dataoff; ents=[]; payload=bytearray()
 for src in order:
  _,e,streams=by[src]
  for n,blob in enumerate(streams):
   struct.pack_into('<II',e,112+n*8,cursor,len(blob)); payload.extend(blob); cursor+=len(blob)
  ents.append(bytes(e))
 header=struct.pack('<4sHHHHII12s',b'UZLP',7,32,144,count,32,dataoff,b'\0'*12)
 a.output.write_bytes(header+b''.join(ents)+payload)
 print(f'PASS: preserved {len(prev)} selector positions, appended {len(additions)}, total {count} solo')
if __name__=='__main__': main()
