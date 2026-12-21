"""Three original BG3 wipe keyframes, on black, for the compact display."""
import json,hashlib
import numpy as np
from PIL import Image
from game_resources import image as resource_image
from frontend_palette import choose,indexer,page
from pathlib import Path
R=Path(__file__).resolve().parents[1]
def generate(out):
 images=[];sources=[]
 for index,tick in enumerate((1394,1412,1430)):
  im=resource_image(f'z/{index}.png');images.append(im)
  sources.append(dict(tick=tick,path=f'assets/resources/graphics/z/{index}.png',sha256=hashlib.sha256(im.tobytes()).hexdigest()))
 combat=json.loads((out/'assets.json').read_text())['palettes'];palette=choose([(im,1) for im in images],combat);indices=indexer(palette)
 pages=[]
 for n,im in enumerate(images):
  a=np.ones((128,400),np.uint8);p=indices(im);a[:6,120:280]=p[:6];a[16:,120:280]=p[6:]
  pages.append(page(((a[:,::2]<<4)|a[:,1::2]).tobytes(),palette));im.save(out/f'z-frame-{n}.png')
 (out/'z-transition-source.json').write_text(json.dumps(dict(frames=sources,palette=palette,ticks_per_frame=16,duration=48,note='Original BG3 artwork on black; three keyframes simplify the original continuous wipe.'),indent=2))
 return b''.join(pages)
