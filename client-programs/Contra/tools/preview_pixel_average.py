"""Compare two/four-pixel averaging in the Uzebox DAC color space.

Offline visual study only. Does not modify assets or the verified test UZE.
RGB averages are computed before DAC quantization. These previews use encoded
RGB arithmetic, not a linear-light/CRT simulation, and use no dithering.
"""
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/pixel-average'
DAC=np.array([(round((v&7)*255/7),round(((v>>3)&7)*255/7),round((v>>6)*255/3))
              for v in range(256)],dtype=np.int32)


def average(a,method):
    a=np.asarray(a,dtype=np.float64)
    tl=a[0::2,0::2];tr=a[0::2,1::2];bl=a[1::2,0::2];br=a[1::2,1::2]
    if method=='nearest':return tl
    if method=='horizontal':return (tl+tr)/2
    if method=='vertical':return (tl+bl)/2
    if method=='box':return (tl+tr+bl+br)/4
    raise ValueError(method)


def quantize(a,colors=DAC):
    shape=a.shape[:-1]
    unique,inverse=np.unique(a.reshape(-1,3),axis=0,return_inverse=True)
    error=((unique[:,None,:]-colors[None,:,:])**2).sum(axis=2)
    return np.argmin(error,axis=1)[inverse].reshape(shape)


def fit_palette(histogram):
    """Weighted DAC medoids; black fixed; 14 other useful scene colors.

    Palette slot zero is reserved for sprite transparency and slot one is
    opaque black, matching the current renderer's 15 visible-color budget.
    """
    centers=[0]
    for _ in range(14):
        error=((DAC[:,None,:]-DAC[centers][None,:,:])**2).sum(axis=2).min(axis=1)
        centers.append(int(np.argmax(error*histogram)))
    for _ in range(40):
        assign=((DAC[:,None,:]-DAC[centers][None,:,:])**2).sum(axis=2).argmin(axis=1)
        updated=[0]
        for cluster in range(1,15):
            weights=histogram*(assign==cluster)
            if weights.sum():
                mean=(DAC*weights[:,None]).sum(axis=0)/weights.sum()
                errors=((DAC-mean)**2).sum(axis=1)
                for used in updated:errors[used]=np.inf
                updated.append(int(errors.argmin()))
            else:updated.append(centers[cluster])
        if centers==updated:break
        centers=updated
    return centers


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    source=Image.open(ROOT/'build/jungle/reference/jungle.png').convert('RGB')
    stage=Image.open(ROOT/'build/jungle/jungle-original.png').convert('RGB')
    methods=[('nearest','Nearest'),('horizontal','2 pixels / horizontal'),
             ('vertical','2 pixels / vertical'),('box','4 pixels / 2 x 2')]
    board=Image.new('RGB',(2160,1130),'#151a22');draw=ImageDraw.Draw(board)
    font=lambda size:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',size)
    draw.text((24,12),'CONTRA / AVERAGING INTO THE UZEBOX PALETTE',font=font(28),fill='#f1f5f9')
    draw.text((24,53),'128 x 112, enlarged 4x. RGB averaging before RGB332 quantization. No dithering or CRT simulation.',font=font(19),fill='#b3bdcc')
    draw.text((24,91),'Top: full 256-color DAC reference. Bottom: scene palette fitted to the current 4bpp renderer (15 visible colors + transparency).',font=font(17),fill='#b3bdcc')
    report=[]
    for i,(method,label) in enumerate(methods):
        desired=average(source,method)
        indices=quantize(desired)
        stage_indices=quantize(average(stage,method))
        histogram=np.bincount(stage_indices.reshape(-1),minlength=256)+4*np.bincount(indices.reshape(-1),minlength=256)
        centers=fit_palette(histogram)
        full=DAC[indices].astype(np.uint8)
        limited=DAC[centers][quantize(desired,DAC[centers])].astype(np.uint8)
        for row,(name,pixels) in enumerate([('dac256',full),('scene15',limited)]):
            im=Image.fromarray(pixels)
            assert im.size==(128,112)
            assert np.all(np.any(np.all(pixels[:,:,None,:]==DAC[None,None,:,:],axis=3),axis=2))
            if row==1:assert len(np.unique(pixels.reshape(-1,3),axis=0))<=15
            im.save(OUT/f'{method}-{name}-128x112.png')
            x=24+i*536;y=148+row*490
            count=len(np.unique(pixels.reshape(-1,3),axis=0))
            draw.text((x,y-27),f'{label} / {count} colors',font=font(20),fill='#f5c879')
            board.paste(im.resize((512,448),Image.Resampling.NEAREST),(x,y))
        report.append(dict(method=method,dac_colors=int(len(np.unique(indices))),
                           scene_colors=int(len(np.unique(limited.reshape(-1,3),axis=0))),
                           scene_dac_codes=centers))
    board.save(OUT/'comparison.png')
    source.resize((512,448),Image.Resampling.NEAREST).save(OUT/'original-256x224-enlarged.png')
    manifest=dict(source='build/jungle/reference/jungle.png',
                  palette_training='All four Jungle background screens plus 4x weight on the captured frame for sprites/HUD.',
                  averaging='Arithmetic mean of encoded RGB, then nearest RGB332 DAC color; no dithering.',
                  phase='Top-left sample for nearest; top source row for horizontal; left source column for vertical.',
                  renderer_unchanged=True,results=report)
    (OUT/'comparison.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    print(OUT/'comparison.png')


if __name__=='__main__':main()
