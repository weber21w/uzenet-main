"""Reconstruct static stage layers from executed SNES snapshots (no HUD/OAM)."""
import json
import numpy as np
from PIL import Image
from graphics import background,snapshot
from game_resources import image as resource_image

def source_stage(base):
 """Development extraction helper; ordinary exports load curated stage PNGs."""
 m,v,p=snapshot(base);stage=Image.new('RGBA',(512,224),tuple(map(int,p[0]))+(255,))
 for priority in (0,1):
  for layer in (1,0):
   if not m['main']&(1<<layer):continue
   _,im=background(base,layer);a=np.array(im);b=m['bg'][layer];unit=16 if b['tile_size'] else 8
   rows,cols=a.shape[0]//unit,a.shape[1]//unit;mask=np.zeros((rows,cols),bool)
   for y in range(rows):
    for x in range(cols):
     page=y//32*(2 if cols==64 else 1)+x//32
     addr=(b['map']*2+page*2048+((y%32)*32+x%32)*2)&65535
     mask[y,x]=((v[(addr+1)&65535]>>5)&1)==priority
   a[:,:,3]*=np.repeat(np.repeat(mask,unit,0),unit,1)
   # Align each plane at the captured camera, retaining a 512-pixel world.
   yy=(np.arange(224)+b['y']+1)%a.shape[0]
   xx=(np.arange(512)+b['x']-128)%a.shape[1]
   stage.alpha_composite(Image.fromarray(a[yy[:,None],xx]))
 ground=169*224/192
 stage=stage.convert('RGB').resize((400,128),Image.Resampling.NEAREST,box=(0,ground-ground/1.25,512,ground+(224-ground)/1.25))
 return stage

def generate(root,out,meta):
 palette=np.array(meta['palettes'],np.uint16)
 rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.int32)
 # Match the fixed reserved dark shade used by CaptureInput.
 header=(out/'assets.h').read_text()
 extra=int(header.split('#define SUPER_BG_COLOR ')[1].split()[0]);rgb[15]=[(extra&7)*255//7,((extra>>3)&7)*255//7,(extra>>6)*85]
 def encode(im,dark=False):
  a=np.asarray(im).astype(np.int32)
  if dark:a=np.maximum(0,(a*31+127)//255-12)*255//31
  colors=rgb if dark else rgb[1:15]
  p=np.argmin(((a[:,:,:,None]-colors.T[None,None,:,:])**2).sum(axis=2),axis=2).astype(np.uint8)+(0 if dark else 1)
  return bytes(((p[:,::2]<<4)|p[:,1::2]).ravel()),Image.fromarray(rgb[p].astype(np.uint8))
 result=[]
 for fighter in json.loads((root/'assets/fighters.json').read_text()):
  name=fighter.get('key',fighter['name'].lower())
  stage=resource_image(f'stages/{name}.png')
  normal,preview=encode(stage);dark,_=encode(stage,True)
  (out/f'stage-{name}.bin').write_bytes(normal+dark)
  preview.save(out/f'stage-{name}.png');result.append(normal+dark)
 return result
