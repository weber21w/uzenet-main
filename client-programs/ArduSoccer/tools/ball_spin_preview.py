#!/usr/bin/env python3
"""Enlarged art preview; Pillow is optional and never used by the ROM build."""
from pathlib import Path
from PIL import Image,ImageDraw
from ball_frames import frames,MASK
ROOT=Path(__file__).resolve().parents[1]

def main():
    data=frames();images=[]
    for tick in range(32):
        out=Image.new('RGB',(320,4*88),(24,24,24));draw=ImageDraw.Draw(out)
        for row,(label,dx,dy) in enumerate((('HORIZONTAL',1,0),('VERTICAL',0,1),('DIAGONAL /',1,-1),('DIAGONAL \\',1,1))):
            ax=(-dy*tick*8)&255;ay=(dx*tick*8)&255
            pose=(ax>>5)*8+(ay>>5)
            ball=Image.new('RGB',(10,10),(0,109,0));pixels=ball.load()
            for y in range(8):
                for x in range(8):
                    if MASK[y]&(128>>x):pixels[x+1,y+1]=(255,255,255) if data[pose*8+y]&(128>>x) else (0,0,0)
            draw.text((12,row*88+34),label,fill='white')
            out.paste(ball.resize((80,80),Image.Resampling.NEAREST),(204,row*88+4))
        images.append(out)
    output=ROOT/'build/ball-spin.gif';output.parent.mkdir(exist_ok=True)
    images[0].save(output,save_all=True,append_images=images[1:],duration=40,loop=0,disposal=2)
    images[0].save(ROOT/'build/ball-spin-preview.png')
    print(output)
if __name__=='__main__':main()
