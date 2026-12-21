"""Software-render an illustrative 160x192 frame from the ROM extractions.

This is a pixel/palette simulation, not a frame from a working AVR raster.
"""
import json, math
from pathlib import Path
import numpy as np
from PIL import Image
from graphics import background, snapshot, screen

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/screenshot-simulation'
OUT.mkdir(parents=True,exist_ok=True)
ASSETS=ROOT/'build/extracted'
BASE=ROOT/'build/ryu/002400'
W,H=160,192

def quant332(a):
    a=np.asarray(a,dtype=np.uint16)
    levels=np.array([7,7,3],dtype=np.uint16)
    return (((a*levels+127)//255)*255//levels).astype(np.uint8)

m,v,p=snapshot(BASE)
stage=Image.new('RGBA',(256,224),tuple(map(int,p[0]))+(255,))
# Respect the two background tile-priority levels so the stage spectators
# appear in front of the aircraft. These registers have 8x8 background tiles.
for priority in (0,1):
    for layer in (1,0):
        _,im=background(BASE,layer)
        pixels=np.array(im);b=m['bg'][layer]
        cols=pixels.shape[1]//8;rows=pixels.shape[0]//8
        mask=np.zeros((rows,cols),dtype=bool)
        for ty in range(rows):
            for tx in range(cols):
                page=(ty//32)*(cols//32)+tx//32
                addr=(b['map']*2+page*2048+((ty%32)*32+tx%32)*2)&65535
                desc=v[addr]|v[(addr+1)&65535]<<8
                mask[ty,tx]=((desc>>13)&1)==priority
        pixels[:,:,3]*=np.repeat(np.repeat(mask,8,axis=0),8,axis=1)
        yy=(np.arange(224)+b['y']+1)%pixels.shape[0]
        xx=(np.arange(256)+b['x'])%pixels.shape[1]
        stage.alpha_composite(Image.fromarray(pixels[yy[:,None],xx[None,:]]))
# The game changes HUD scroll/window state mid-frame. Reuse only the clean
# top/bottom strips from the verified capture, outside either fighter's pixels.
reference=screen(BASE).convert('RGBA')
stage.paste(reference.crop((0,0,256,56)),(0,0))
stage.paste(reference.crop((0,208,256,224)),(0,208))
stage.convert('RGB').save(OUT/'stage-source-256x224.png')
stage=stage.convert('RGB').resize((W,H),Image.Resampling.NEAREST)
stage=Image.fromarray(quant332(stage))
wide=stage.copy()
# Conservative experiment: one global 16-color stage/HUD palette; fighters
# retain their independent colors via the proposed RGB332 span caches.
reduced=stage.quantize(colors=16,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
reduced=Image.fromarray(quant332(reduced))
stage_colors=len(np.unique(np.array(reduced).reshape(-1,3),axis=0))

def add_fighter(canvas,name,x,feet,flip,scale=1.0,centered=False):
    ps=json.loads((ASSETS/name/'poses.json').read_text())
    r=ps[0]
    raw=np.frombuffer((ASSETS/name/'pose-000.4bpp').read_bytes(),dtype=np.uint8)
    a=np.stack((raw>>4,raw&15),axis=1).ravel()[:r['width']*r['height']].reshape(r['height'],r['width'])
    a=np.array(Image.fromarray(a).resize((math.ceil(r['width']*W/256*scale),math.ceil(r['height']*H/224*scale)),Image.Resampling.NEAREST))
    if flip:a=a[:,::-1]
    palette=quant332(r['palette'])
    rgba=np.concatenate((palette[a],((a!=0)*255).astype(np.uint8)[...,None]),axis=2)
    sprite=Image.fromarray(rgba)
    if centered:x=round(x-sprite.width/2)
    canvas.paste(sprite,(x,feet-sprite.height),sprite)
    return sprite.size

reduced.save(OUT/'stage16-background.png')
for label,canvas in (('stage16',reduced),('stage_rgb332',wide)):
    add_fighter(canvas,'ryu',38,169,False)
    add_fighter(canvas,'ken',98,169,True)
    canvas.save(OUT/f'{label}-160x192.png')
    # Nominal 4:3 presentation; rectangular display pixels, no blur/CRT filter.
    canvas.resize((640,480),Image.Resampling.NEAREST).save(OUT/f'{label}-display.png')

(OUT/'assumptions.json').write_text(json.dumps(dict(
    width=W,height=H,display_width=640,display_height=480,
    display_aspect='nominal 4:3, nearest-neighbor; exact TV geometry remains undecided',
    stage_palette_colors=stage_colors,fighter_palette='independent RGB332',
    poses=dict(ryu=0,ken=0),
    notes=['Software mock screenshot from extracted assets, not an emulated Uzebox frame.',
           'Stage/HUD globally reduced to at most 16 RGB332 colors in stage16 variant.',
           'Stage RGB332 variant keeps all converted stage colors for comparison.',
           'HUD and static stage decoration are baked into this illustrative background.',
           'Fighters placed manually in neutral facing poses; no gameplay simulated.',
           'Palette restrictions, HUD update cost, stage animation and raster timing remain unproven.']),indent=2))
print(f'Saved {OUT}; conservative stage/HUD colors: {stage_colors}')
