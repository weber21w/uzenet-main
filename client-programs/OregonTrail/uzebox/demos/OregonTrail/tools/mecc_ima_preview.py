#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageDraw
import argparse

# MECC .IMA container, as used by Oregon Trail 1.4.
# word 0: image slot count
# count x 16-bit pointers follow; high bit is an image flag
# one final 16-bit end pointer follows.
# Most bitmap records begin [width_bytes,height] followed by this packed stream:
#   00..3F : copy (token+1) literal bytes
#   40..7F : repeat next byte ((token&63)+1) times
#   80..BF, C1..FF : repeat the next two bytes ((token&63)+1) times
#   C0 : end record (a following zero is padding, not part of the opcode)

def parse_ima(path):
    b=Path(path).read_bytes()
    count=int.from_bytes(b[0:2], 'little')
    ptrs=[int.from_bytes(b[2+2*i:4+2*i], 'little') for i in range(count)]
    end=int.from_bytes(b[2+2*count:4+2*count], 'little')
    locs=[p & 0x7fff for p in ptrs if (p & 0x7fff)]
    recs=[]
    for idx,raw in enumerate(ptrs):
        off=raw & 0x7fff
        if not off: continue
        stop=min([x for x in locs if x>off] + [end or len(b),len(b)])
        recs.append((idx,bool(raw&0x8000),off,b[off:stop]))
    return recs

def unpack_bitmap(rec):
    if len(rec)<4: return None
    w,h=rec[0],rec[1]
    src=rec[2:]
    out=bytearray(); i=0
    while i < len(src):
        c=src[i]; i+=1
        if c==0xC0:
            break
        n=(c & 0x3f)+1
        op=c>>6
        if op==0:
            if i+n>len(src): return None
            out += src[i:i+n]; i+=n
        elif op==1:
            if i>=len(src): return None
            out += bytes([src[i]])*n; i+=1
        else:
            if i+2>len(src): return None
            out += src[i:i+2]*n; i+=2
    if len(out) != w*h:
        return None
    return w,h,bytes(out)

PALETTE = {
    'black':(0,0,0), 'white':(255,255,255),
    'purple':(196,64,255), 'green':(32,220,80),
    'blue':(40,110,255), 'orange':(255,130,20)
}

def colmajor_to_rowmajor(wb,h,data):
    if len(data) != wb*h:
        raise ValueError('bitmap size does not match dimensions')
    return bytes(data[xb*h+y] for y in range(h) for xb in range(wb))

def hgr_rgb(wb,h,data):
    W=wb*7
    im=Image.new('RGB',(W,h),PALETTE['black'])
    pix=im.load()
    for y in range(h):
        row=[data[xb*h+y] for xb in range(wb)]
        bits=[]; phases=[]
        for bi,v in enumerate(row):
            phase=(v>>7)&1
            for k in range(7):
                bits.append((v>>k)&1); phases.append(phase)
        for x,on in enumerate(bits):
            if not on: continue
            left=(x>0 and bits[x-1]); right=(x+1<W and bits[x+1])
            if left or right:
                c='white'
            else:
                ph=phases[x]
                if ph==0: c='purple' if (x&1)==0 else 'green'
                else: c='blue' if (x&1)==0 else 'orange'
            pix[x,y]=PALETTE[c]
    return im

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('ima'); ap.add_argument('outdir')
    ap.add_argument('--scale',type=int,default=4)
    a=ap.parse_args(); out=Path(a.outdir);out.mkdir(parents=True,exist_ok=True)
    decoded=[]
    for idx,flag,off,rec in parse_ima(a.ima):
        u=unpack_bitmap(rec)
        if not u:
            print(f'index {idx}: unsupported/alternate record at ${off:04X}')
            continue
        wb,h,raw=u
        rowmajor=colmajor_to_rowmajor(wb,h,raw)
        (out/f'image_{idx:02d}_{wb*7}x{h}.hgrrow').write_bytes(rowmajor)
        im=hgr_rgb(wb,h,raw)
        im.save(out/f'image_{idx:02d}_{wb*7}x{h}.png')
        decoded.append((idx,im,wb*7,h))
        print(f'index {idx}: {wb} bytes x {h} = {wb*7}x{h}')
    if decoded:
        scale=a.scale; margin=8; labelh=16
        widths=[w*scale for _,_,w,h in decoded]
        heights=[h*scale+labelh for _,_,w,h in decoded]
        sheet=Image.new('RGB',(max(widths)+margin*2,sum(heights)+margin*(len(decoded)+1)),(40,40,40))
        d=ImageDraw.Draw(sheet); y=margin
        for idx,im,w,h in decoded:
            d.text((margin,y),f'index {idx}: {w}x{h}',fill=(255,255,255)); y+=labelh
            r=im.resize((w*scale,h*scale),Image.Resampling.NEAREST)
            sheet.paste(r,(margin,y)); y+=h*scale+margin
        sheet.save(out/'contact_sheet.png')

if __name__=='__main__': main()
