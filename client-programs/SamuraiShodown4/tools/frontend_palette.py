"""Screen-local RGB332 palettes with stable black/red/white UI indices."""
import numpy as np
from shared_palette import histogram,rgb

def choose(images,combat):
 h=histogram(images);used=np.flatnonzero(h)
 p=np.stack((used//1024,(used//32)%32,used%32),axis=-1)*255//31
 d=((p[:,None,:]-rgb(np.arange(256))[None,:,:])**2).sum(axis=2)
 chosen=[0,7,255];best=d[:,chosen].min(axis=1)
 while len(chosen)<14:
  cost=(np.minimum(best[:,None],d)*h[used,None]).sum(axis=0)
  cost[chosen]=np.inf;chosen.append(int(cost.argmin()));best=np.minimum(best,d[:,chosen[-1]])
 palette=list(map(int,combat));free=iter(chosen[3:])
 for i in range(1,15):
  if palette[i] not in (0,7,255):palette[i]=next(free)
 palette[0]=palette[15]=0
 return palette

def indexer(palette):
 c=rgb(palette[1:15])
 def indices(im):
  a=np.asarray(im).astype(np.int32)[:,:,:3]
  return (((a[:,:,None,:]-c[None,None,:,:])**2).sum(axis=3).argmin(axis=2)+1).astype(np.uint8)
 return indices

def page(raw,palette):
 # The first 32 world pixels are outside the fixed visible crop (120..279).
 return bytes(palette)+raw[16:]
