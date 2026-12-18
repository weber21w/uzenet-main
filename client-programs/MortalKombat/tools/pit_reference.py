"""Decode a resident Pit background and independently positioned victim."""
import struct
from pathlib import Path
import numpy as np
def frame(data,bundle,victim,tick,facing,origin,darken=False):
 cache=data[bundle['offset']:bundle['offset']+bundle['bytes']]
 header=struct.unpack_from('<I',cache,(49+victim)*4)[0];t=min(tick//4,99)
 address=struct.unpack_from('<I',cache,header+t*8)[0];tiles=struct.unpack_from('<I',cache,224)[0]
 ids=np.frombuffer(cache[address:address+640],'<u2')
 raw=np.frombuffer(cache[tiles:tiles+bundle['pit_tiles']*32],np.uint8).reshape(-1,8,4)[ids].reshape(16,20,8,4).transpose(0,2,1,3).reshape(128,80)
 result=np.stack((raw>>4,raw&15),-1).reshape(128,160)
 if facing:result=result[:,::-1].copy()
 else:result=result.copy()
 if darken:
  palette=np.frombuffer((Path(__file__).resolve().parents[1]/"build/actors/MK.DAT").read_bytes()[:16],np.uint8).astype(float)
  colors=np.stack((palette%8,(palette//8)%8,(palette//64)*7/3),-1)
  remap=((colors[:,None]*.4-colors[None,:])**2).sum(-1).argmin(-1).astype(np.uint8)
  result=remap[result]
 a,x,y,w,h=struct.unpack_from('<IhBBB',cache,header+800+t*9)
 x=(origin+(48-x-w if facing else x))&~1
 a+=facing*w*h//2;raw=np.frombuffer(cache[a:a+w*h//2],np.uint8).reshape(h,w//2)
 pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w)
 l=max(0,x);r=min(160,x+w);b=min(128,y+h)
 if r>l and b>y:
  art=pixels[:b-y,l-x:r-x];dest=result[y:b,l:r];dest[art!=0]=art[art!=0]
 return result
