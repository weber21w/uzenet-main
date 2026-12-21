#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import argparse

SCENE_W=120
SCENE_H=80
TW=8
TH=8
TILES_W=SCENE_W//TW
TILES_H=SCENE_H//TH
MAGENTA=(218,0,218)


def qrgb(rgb):
    r,g,b=rgb[:3]
    rv=round(r*7/255); gv=round(g*7/255); bv=round(b*3/255)
    return (round(rv*255/7),round(gv*255/7),round(bv*255/3))


def bbggrrr(rgb):
    r,g,b=qrgb(rgb)
    rv=round(r*7/255); gv=round(g*7/255); bv=round(b*3/255)
    return (bv<<6)|(gv<<3)|rv


def quantize(im):
    out=Image.new('RGB',im.size)
    src=im.convert('RGB')
    for y in range(im.height):
        for x in range(im.width):
            out.putpixel((x,y),qrgb(src.getpixel((x,y))))
    return out


def paste_magenta(dst,src,xy):
    src=src.convert('RGB')
    x0,y0=xy
    for y in range(src.height):
        dy=y0+y
        if dy<0 or dy>=dst.height: continue
        for x in range(src.width):
            dx=x0+x
            if dx<0 or dx>=dst.width: continue
            p=src.getpixel((x,y))
            if p==MAGENTA: continue
            dst.putpixel((dx,dy),qrgb(p))


def paste_black_bg(dst,src,xy):
    # The authored bomb strip is on black. Treat only edge-connected black as
    # transparent so it can land on Bomberman's head without a black rectangle,
    # while enclosed black outline/detail pixels remain intact.
    src=quantize(src)
    w,h=src.size
    bg=set()
    stack=[]
    for x in range(w): stack.extend(((x,0),(x,h-1)))
    for y in range(h): stack.extend(((0,y),(w-1,y)))
    while stack:
        x,y=stack.pop()
        if (x,y) in bg or src.getpixel((x,y))!=(0,0,0): continue
        bg.add((x,y))
        if x: stack.append((x-1,y))
        if x+1<w: stack.append((x+1,y))
        if y: stack.append((x,y-1))
        if y+1<h: stack.append((x,y+1))
    x0,y0=xy
    for y in range(h):
        for x in range(w):
            if (x,y) in bg: continue
            dx,dy=x0+x,y0+y
            if 0<=dx<dst.width and 0<=dy<dst.height:
                dst.putpixel((dx,dy),src.getpixel((x,y)))


def scene(logo,bomber=None,bpos=None,bomb=None,bombpos=None,flash=False):
    if flash:
        return Image.new('RGB',(SCENE_W,SCENE_H),(255,255,255))
    im=Image.new('RGB',(SCENE_W,SCENE_H),(0,0,0))
    im.paste(quantize(logo),(24,48))
    if bomber is not None:
        paste_magenta(im,bomber,bpos)
    if bomb is not None:
        paste_black_bg(im,bomb,bombpos)
    return im


def tile_bytes(im,tx,ty):
    return bytes(bbggrrr(im.getpixel((tx*TW+x,ty*TH+y))) for y in range(TH) for x in range(TW))


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--logo',type=Path,required=True)
    ap.add_argument('--bomb',type=Path,required=True)
    ap.add_argument('--fall',type=Path,required=True)
    ap.add_argument('--jump',type=Path,required=True)
    ap.add_argument('--stunned',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()

    logo=Image.open(a.logo).convert('RGB')
    if logo.size!=(72,24):
        raise SystemExit(f'logo must be 72x24, got {logo.size}')
    bs=Image.open(a.bomb).convert('RGB')
    fs=Image.open(a.fall).convert('RGB')
    js=Image.open(a.jump).convert('RGB')
    ss=Image.open(a.stunned).convert('RGB')
    if bs.size!=(16,48):
        raise SystemExit(f'bomb strip must be 16x48, got {bs.size}')
    if fs.size[1]!=24 or fs.size[0] < 32:
        raise SystemExit(f'fall strip unexpected size {fs.size}')
    if js.size[1] < 24 or js.size[0] < 32:
        raise SystemExit(f'jump strip unexpected size {js.size}')
    if ss.size[0] < 47 or ss.size[1] < 24:
        raise SystemExit(f'stunned strip unexpected size {ss.size}')

    bombs=[bs.crop((0,i*16,16,(i+1)*16)) for i in range(3)]
    front=fs.crop((16,0,32,24))
    stunned_frames=[ss.crop((0,0,15,26)),ss.crop((16,0,31,26)),ss.crop((32,0,47,26))]
    jump=js.crop((16,0,32,24))

    frames=[]
    durations=[]
    names=[]
    def add(name,im,dur):
        names.append(name)
        frames.append(im)
        durations.append(dur)

    add('logo',scene(logo),26)
    for n,y in enumerate((-20,-12,-4,4,12,20,24)):
        add(f'fall{n}',scene(logo,front,(52,y)),4 if n<6 else 10)
    for n,y in enumerate((-12,-4,4,12,16)):
        add(f'bombdrop{n}',scene(logo,front,(52,24),bombs[0],(52,y)),4)
    bombseq=[0,1,2,1,2,1]
    for n,bm in enumerate(bombseq):
        fr=stunned_frames[n%3]
        add(f'stunned{n}',scene(logo,fr,(52,22),bombs[bm],(52,16)),6)
    add('jump0',scene(logo,jump,(48,18),bombs[2],(52,16)),5)
    add('jump1',scene(logo,jump,(42,10),bombs[2],(52,16)),5)
    add('jump2',scene(logo,jump,(34,2),bombs[2],(52,16)),5)
    add('flash',scene(logo,flash=True),8)

    blank=bytes([0]*64)
    unique=[blank]
    index={blank:0}
    maps=[]
    for im in frames:
        mp=[]
        for ty in range(TILES_H):
            for tx in range(TILES_W):
                t=tile_bytes(im,tx,ty)
                if t not in index:
                    if len(unique)>=256:
                        raise SystemExit('intro tile count exceeds 255')
                    index[t]=len(unique)
                    unique.append(t)
                mp.append(index[t])
        maps.append(mp)

    lines=[
        '/* Generated by tools/build_intro_anim.py from authored intro PNGs. */',
        f'#define INTRO_ANIM_TILE_COUNT {len(unique)}U',
        f'#define INTRO_ANIM_FRAME_COUNT {len(frames)}U',
        f'#define INTRO_ANIM_W {TILES_W}U',
        f'#define INTRO_ANIM_H {TILES_H}U',
        'const char IntroAnimTiles[] PROGMEM = {'
    ]
    for i,t in enumerate(unique):
        lines.append(f'  /* tile {i} */')
        for j in range(0,64,16):
            lines.append('  '+','.join(f'0x{x:02x}' for x in t[j:j+16])+',')
    lines.append('};')
    lines.append(f'const u8 IntroAnimMaps[{len(frames)}U*{TILES_W*TILES_H}U] PROGMEM = {{')
    for name,mp in zip(names,maps):
        lines.append(f'  /* {name} */')
        for j in range(0,len(mp),30):
            lines.append('  '+','.join(str(x) for x in mp[j:j+30])+',')
    lines.append('};')
    lines.append(f'const u8 IntroAnimDuration[{len(frames)}U] PROGMEM = {{')
    lines.append('  '+','.join(str(x) for x in durations)+',')
    lines.append('};')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_text('\n'.join(lines)+'\n')
    print(f'{a.output}: {len(frames)} frames, {len(unique)} unique tiles, {sum(durations)} vsyncs')

if __name__=='__main__':
    main()
