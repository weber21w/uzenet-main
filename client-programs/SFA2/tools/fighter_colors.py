"""Alternate costumes, applied before shared-palette quantization.

Only the original clothing palette entries change. Skin and alpha remain intact.
The precolored bank costs SPI capacity, not per-pixel rendering work.
"""
import numpy as np
from PIL import Image

CLOTHING = [
 [(115,131,115),(148,164,148),(180,197,180),(197,230,213),(246,246,246)],
 [(139,0,0),(156,0,0),(189,0,0),(222,0,0),(246,65,0)],
 [(65,32,115),(98,65,148),(131,98,180)],
 [(0,49,32),(0,65,32),(0,82,49),(0,98,65),(0,131,82)],
 [(0,0,65),(0,16,98),(0,32,131),(0,32,164),(0,49,213),(0,98,246),(0,148,246)],
 [(32,0,115),(65,0,148),(98,0,180),(131,0,213),(164,0,246)],
 [(65,0,0),(115,0,0),(148,0,0),(197,0,0),(230,0,0),(246,82,0)],
 [(197,32,65),(213,65,98),(230,98,131),(246,131,164),(230,180,213)],
 [(98,0,0),(148,0,0),(197,0,0),(230,0,0),(246,65,0)],
 [(65,65,49),(82,82,65),(98,115,98),(131,148,131)],
 [(32,32,32),(41,41,41),(49,49,49),(65,65,82)],
 [(98,0,0),(148,0,0),(180,0,0),(246,0,0)],
 [(115,82,0),(148,115,0),(180,131,0),(213,164,0),(246,213,0)],
 [(82,65,131),(115,115,164)],
 [(65,0,32),(82,32,49),(98,49,65),(115,65,82),(148,32,65),(197,49,82),(246,49,98)],
 [(49,32,115),(98,82,164)],
 [(0,49,82),(0,65,148),(0,98,180),(0,131,230)],
 [(164,82,0),(197,115,0),(230,148,0),(246,197,0)],
]
# Cyan/blue Ryu and Ken; red Sagat, Charlie, and Chun-Li.
def alternate(im,fighter):
 a=np.array(im);original=a[:,:,:3].copy();shades=CLOTHING[fighter]
 for i,color in enumerate(shades):
  t=i/max(1,len(shades)-1)
  target=(int(35*t),int(90+165*t),int(150+105*t)) if fighter<2 or 6<=fighter<13 or fighter in (14,17) else (int(110+145*t),int(55*t),int(30*t))
  a[:,:,:3][np.all(original==color,axis=2)]=target
 return Image.fromarray(a)
