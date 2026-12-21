"""Re-export only fixed-size selection pages; relink_fifo repacks the result."""
import json
from pathlib import Path
import numpy as np
from selection_assets import generate
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());p=np.array(m['palettes'][1:15],np.int32)
rgb=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1)
def indices(im):
 a=np.asarray(im).astype(np.int32)
 return (np.argmin(((a[:,:,:3,None]-rgb.T[None,None,:,:])**2).sum(axis=2),axis=2)+1).astype(np.uint8)
def pack(a):return bytes(((a[:,::2]<<4)|a[:,1::2]).ravel())
pages=generate(R,O,indices,m['hud_colors'],pack)
assert len(pages)==m['selection_bytes']
p=O/'WALK.DAT';data=bytearray(p.read_bytes());start=m['selection_offset']
data[start:start+len(pages)]=pages;p.write_bytes(data)
