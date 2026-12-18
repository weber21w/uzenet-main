"""Native MK glyphs from the ROUND 1 VDP snapshot; no substitute font."""
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
ROOT=Path(__file__).resolve().parents[1]
v=VDP(ROOT/'build/sequence-start/001900.vdp')
CHARS='0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ'
def text_image(label,small=False,color=(255,0,0,255)):
    width,height=(6,8) if small else (8,16)
    out=Image.new('RGBA',(len(label)*width,height))
    for n,ch in enumerate(label):
        if ch==' ':continue
        if ch in CHARS:
            i=CHARS.index(ch)
            a=v.tiles[0x58c+i] if small else np.concatenate((v.tiles[0x4d1+i*2],v.tiles[0x4d2+i*2]))
        elif ch=='-':a=v.tiles[0x5b1] if small else np.repeat(v.tiles[0x5b1],2,axis=0)
        else:raise ValueError(ch)
        rgba=np.zeros((*a.shape,4),np.uint8);rgba[a!=0]=[0,0,0,255]
        foreground=np.max(v.colors[a+(32 if small or ch=='-' else 0)],axis=2)>40
        rgba[(a!=0)&foreground]=color
        im=Image.fromarray(rgba).resize((width,height),Image.Resampling.NEAREST)
        out.alpha_composite(im,(n*width,0))
    return out
