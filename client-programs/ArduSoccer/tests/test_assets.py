#!/usr/bin/env python3
"""Check packed runtime art against the original per-pixel source artwork."""
from pathlib import Path
import re,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from generate_colour_assets import parse
raw=parse(ROOT/'Soccer/Generated/Pitch.inc.h')
new=parse(ROOT/'Uzebox/Generated/ColourAssets.inc.h')
packed=new['playerSprites'];crops=new['playerCrop'];pixels=0
for frame in range(len(crops)//6):
    desc=crops[frame*6:frame*6+6];offset=int.from_bytes(desc[:2],'little')
    left,top,width,height=desc[2:];stride=(width+7)//8
    for y in range(height):
        for x in range(width):
            sx=x+left;sy=y+top;at=frame*32+(sy//8)*16+sx;mask=1<<(sy%8)
            alpha=bool(raw['playerSpriteMask'][at]&mask)
            white=bool(raw['whitePlayerSprite'][at]&mask)
            black=bool(raw['blackPlayerSprite'][at]&mask)
            ref=at<len(raw['refereeSprite']) and bool(raw['refereeSprite'][at]&mask)
            kit=white and not black and alpha
            p=packed[(offset+y*stride+x//8)*5:][:5];bit=128>>(x%8)
            expected=(alpha,kit,alpha and white,alpha and (black or kit),alpha and ref)
            assert tuple(bool(v&bit) for v in p)==expected,(frame,x,y)
            pixels+=1
alphabet='!-:0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ'
used=set('0123456789!-:'+''.join(re.findall(r'PSTR\("([^"\n]*)"\)',(ROOT/'Soccer/Match.cpp').read_text())))
for index,char in enumerate(alphabet):
    if char not in used:continue
    mapped=new['largeFontMap'][index]
    for y in range(16):
        for x in range(15):
            original=bool(raw['largeFontData'][index*30+(y//8)*15+x]&(1<<(y%8)))
            actual=bool(new['largeFontData'][mapped*32+y*2+x//8]&(128>>(x%8)))
            assert original==actual,(char,x,y)
print(f'PASS packed art: {pixels} sprite locations, all kits, every used large-font pixel unchanged')
