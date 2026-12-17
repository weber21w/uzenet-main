#!/usr/bin/env python3
"""Recover store illustrations and wagon frames with original HGR shifts.

The source IMAGE coordinates are BUY SUPPLIES500/600/700. Runtime copies these
small rows from the resident dependency; FIRST naming/Matt decode in place.
Wagons retain OREGON TRAIL312/3246's four-bit shift at186,32.
"""
import hashlib,json
from pathlib import Path
from mecc_ima_preview import parse_ima,unpack_bitmap
ROOT=Path(__file__).resolve().parents[1]
ART=(('food',1,150,140),('cloth',4,146,140),('ammo',5,149,140))
def shifted_rows(width,height,col,x):
 bit=x%7;span=width+bool(bit);rows=bytearray(span*height)
 for y in range(height):
  for bx in range(width):
   v=col[bx*height+y]
   for k in range(7):
    target=bit+bx*7+k;offset=y*span+target//7;mask=1<<(target%7)
    rows[offset]=(rows[offset]&~mask)|(mask if v&(1<<k) else 0)
    rows[offset]=(rows[offset]&127)|(v&128)
 return bytes(rows)
def main():
 out=ROOT/'data/generated/scene';parts=[]
 for name,index,x,y in ART:
  _,_,_,rec=next(r for r in parse_ima(ROOT/'reference/extracted/side1/OREGON.IMA') if r[0]==index)
  width,height,col=unpack_bitmap(rec);data=shifted_rows(width,height,col,x)
  path=out/f'store_{name}.hgrrow';path.write_bytes(data)
  parts.append(dict(name=name,index=index,x=x,y=y,byte_x=x//7,width=width+bool(x%7),height=height,sha256=hashlib.sha256(data).hexdigest()))
 (out/'store_art_manifest.json').write_text(json.dumps(parts,indent=2)+'\n')
 wagons=bytearray()
 for frame in range(3):
  _,_,_,rec=next(r for r in parse_ima(ROOT/'reference/extracted/side1/PRAIRIE.IMA') if r[0]==frame)
  width,height,col=unpack_bitmap(rec);wagons+=shifted_rows(width,height,col,186)
 assert len(wagons)==3*12*28
 (out/'prairie_wagons.hgrrow').write_bytes(wagons)
 print('Exact disk store art:',sum((out/f'store_{p["name"]}.hgrrow').stat().st_size for p in parts),'resident bytes')
if __name__=='__main__':main()
