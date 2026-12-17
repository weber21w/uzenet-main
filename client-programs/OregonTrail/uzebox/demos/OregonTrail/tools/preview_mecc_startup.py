#!/usr/bin/env python3
from pathlib import Path
import argparse,sys
from PIL import Image
sys.path.insert(0,str(Path(__file__).parent))
import a2hgr_tool as hgr
from extract_mecc_font import extract

W,H=280,192

def render_hgr(data:bytes,height:int):
    lin=data+bytes((192-height)*40)
    return Image.frombytes('RGB',(280,192),hgr.render_rgb(lin,exact_boundary=False)).crop((0,0,280,height))

def draw_text(im,descs,glyphs,x,y,s,hspace=2,inverse=False):
    px=im.load(); cx=x
    for c in s:
        ch=ord(c)&0x7f
        if not 0x20<=ch<=0x7f: ch=ord('?')
        i=ch-0x20; adv=descs[i]['advance']; rows=glyphs[i]
        span=adv+hspace
        for gy,row in enumerate(rows):
            for gx in range(span):
                on=(gx<8 and bool(row&(1<<gx)))
                if inverse: on=not on
                xx=cx+gx; yy=y+gy
                if 0<=xx<W and 0<=yy<H: px[xx,yy]=(255,255,255) if on else (0,0,0)
        cx+=span
    return cx

def make_menu(root,descs,glyphs):
    im=Image.new('RGB',(W,H),(0,0,0))
    im.paste(render_hgr((root/'data/generated/startup/FIRST_TITLE_STRIP.hgr').read_bytes(),24),(0,10))
    fl=render_hgr((root/'data/generated/startup/FIRST_FLOURISH_STRIP.hgr').read_bytes(),14)
    im.paste(fl,(0,40)); im.paste(fl,(0,164))
    draw_text(im,descs,glyphs,32,63,'You may:')
    draw_text(im,descs,glyphs,32,85,'  1. Travel the trail')
    draw_text(im,descs,glyphs,32,96,'  2. Learn about the trail')
    draw_text(im,descs,glyphs,32,107,'  3. See the Oregon Top Ten')
    draw_text(im,descs,glyphs,32,118,'  4. Turn sound off')
    draw_text(im,descs,glyphs,32,140,'What is your choice? 1')
    return im

def make_occ(root,descs,glyphs):
    im=Image.new('RGB',(W,H),(0,0,0));fl=render_hgr((root/'data/generated/startup/FIRST_FLOURISH_STRIP.hgr').read_bytes(),14)
    im.paste(fl,(0,5)); im.paste(fl,(0,164))
    for x,y,t in [
        (10,35,'Many kinds of people made the trip to Oregon.'),(10,57,'You may:'),
        (20,79,'1. Be a banker from Boston'),(20,90,'2. Be a carpenter from Ohio'),
        (20,101,'3. Be a farmer from Illinois'),(20,112,'4. Find out the differences'),
        (50,123,'between these choices'),(35,145,'What is your choice? 1')]: draw_text(im,descs,glyphs,x,y,t)
    return im

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('disk1',type=Path); ap.add_argument('outdir',type=Path)
    a=ap.parse_args(); root=Path(__file__).resolve().parents[1]; a.outdir.mkdir(parents=True,exist_ok=True)
    descs,glyphs,_=extract(a.disk1.read_bytes())
    for name,im in [('MAIN_MENU_MECC_FONT_PREVIEW.png',make_menu(root,descs,glyphs)),('OCCUPATION_MECC_FONT_PREVIEW.png',make_occ(root,descs,glyphs))]:
        im.resize((560,384),Image.Resampling.NEAREST).save(a.outdir/name); print(a.outdir/name)
if __name__=='__main__': main()
