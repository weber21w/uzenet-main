#!/usr/bin/env python3
"""Render actual AVR framebuffer captures, with gameplay pixel aspect."""
import argparse,json,re
from pathlib import Path
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--out',type=Path);args=parser.parse_args()
out=args.out if args.out else root/'default/skill-strip-validation'
frames=(out/'notice-frames.bin').read_bytes();palette=(out/'notice-palette.bin').read_bytes()
assert len(frames)==28*3072 and len(palette)==16
tilemaps=(out/'native-tilemaps.bin').read_bytes()
tiles=bytes(int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',(root/'hud_tiles.c').read_text()))
labels=['CLIMB','FLOAT','EXPLODE','BLOCK','STAIRS','DIG SIDE','DIG DIAG','DIG DOWN',
        'TURN','JUMP','RUN','BRIDGE','BAT','CUBE']
def rgb(v):return ((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)
def frame(i):
    data=frames[i*3072:(i+1)*3072];im=Image.new('RGB',(96,64));pixels=im.load()
    for y in range(64):
        for x in range(96):
            v=data[y*48+x//2];index=(v&15) if x&1 else (v>>4)
            pixels[x,y]=rgb(palette[index])
    return im
def presentation(im,index):
    hud=Image.new('RGB',(224,16));pixels=hud.load();expand=(0,0,1,2,3,4,4,4)
    page=tilemaps[index*57:(index+1)*57]
    for y in range(16):
        for x in range(224):
            tile=page[(y//8)*28+x//8]
            pixels[x,y]=rgb(tiles[tile*40+(y%8)*5+expand[x%8]])
    # Approximate the HUD/framebuffer clock-width ratio and 16:128 scanlines.
    result=Image.new('RGB',(298,144));result.paste(hud.resize((298,16),Image.Resampling.NEAREST),(0,0))
    result.paste(im.resize((288,128),Image.Resampling.NEAREST),(5,16));return result
sheet=Image.new('RGB',(656,3*184+24),(28,31,36));draw=ImageDraw.Draw(sheet)
for i,skill in enumerate((0,3,5,6,11,13)):
    x=16+(i%2)*320;y=16+(i//2)*184
    draw.text((x,y),labels[skill],fill=(230,230,230))
    sheet.paste(presentation(frame(skill*2),skill*2),(x,y+20))
sheet.save(out/'skill-strip-preview.png')
flash=Image.new('RGB',(656,184),(28,31,36));draw=ImageDraw.Draw(flash)
for i,text in enumerate(('WHITE FLASH PHASE','YELLOW FLASH PHASE')):
    x=16+i*320;draw.text((x,12),text,fill=(230,230,230))
    flash.paste(presentation(frame(5*2+i),5*2+i),(x,32))
flash.save(out/'skill-strip-flash.png')
atlas=Image.new('RGB',(800,7*58),(28,31,36));draw=ImageDraw.Draw(atlas)
for skill,label in enumerate(labels):
    x=(skill%2)*400+6;y=(skill//2)*58+6
    draw.text((x,y),label,fill=(230,230,230))
    strip=frame(skill*2).crop((0,0,96,7))
    atlas.paste(strip.resize((384,28),Image.Resampling.NEAREST),(x,y+16))
atlas.save(out/'all-skill-descriptions.png')
report=dict(passed=True,actual_avr_frames=28,all_labels=labels,
            preview='skill-strip-preview.png',flash='skill-strip-flash.png',atlas='all-skill-descriptions.png',
            rom_sha256=json.loads((out/'hud-game.json').read_text())['rom_sha256'])
(out/'visual.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
