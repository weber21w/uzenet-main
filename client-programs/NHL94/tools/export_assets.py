#!/usr/bin/env python3
"""Convert rink and skaters solely from the supplied ROM and its local capture.

Sprite format reference: abdulahmad/NHL94SNES, tools/spriteframes.py.
See ATTRIBUTIONS.md for the full credit and pinned revision.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import numpy as np
from PIL import Image
from romtool import normalize, read_rom


def tile(raw):
    a=np.frombuffer(raw,np.uint8).reshape(2,8,2).transpose(1,0,2).reshape(8,4)
    p=np.zeros((8,8),np.uint8)
    for bit in range(4):
        p|=((a[:,bit,None]>>np.arange(7,-1,-1,dtype=np.uint8))&1)<<bit
    return p


def sprite(rom,number):
    virtual=0x828000+struct.unpack_from('<I',rom,0x10000+(number-1)*4)[0]
    a=((virtual>>16)&127)*32768+(virtual&32767)
    pieces,flags=rom[a:a+2]
    first,second,start=struct.unpack_from('<HHH',rom,a+12)
    assert flags&128 and start==22+7*pieces
    gfx=rom[a+start:a+start+first+second]
    canvas=np.zeros((64,64),np.uint8)
    for i in reversed(range(pieces)):
        x,y,attr,big=struct.unpack_from('<hhHB',rom,a+22+7*i)
        size=16 if big else 8
        p=np.zeros((size,size),np.uint8)
        for ty in range(size//8):
            for tx in range(size//8):
                index=(attr&511)+tx+ty*16
                off=index*32 if index<16 else first+(index-16)*32
                assert off+32<=len(gfx)
                p[ty*8:ty*8+8,tx*8:tx*8+8]=tile(gfx[off:off+32])
        if attr&0x4000:p=p[:,::-1]
        if attr&0x8000:p=p[::-1]
        x+=32;y+=40
        x0,y0=max(x,0),max(y,0);x1,y1=min(x+size,64),min(y+size,64)
        if x0<x1 and y0<y1:
            q=p[y0-y:y1-y,x0-x:x1-x];dst=canvas[y0:y1,x0:x1];dst[q!=0]=q[q!=0]
    return canvas[:48,8:56][::2,::2].copy()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rom',type=Path,required=True)
    parser.add_argument('--capture',type=Path,required=True,help='Capture filename stem, e.g. 003000')
    parser.add_argument('--out',type=Path,required=True)
    args=parser.parse_args();out=args.out;out.mkdir(parents=True,exist_ok=True)
    rom,info=normalize(read_rom(args.rom));stem=args.capture
    ram=stem.with_suffix('.wram').read_bytes();vram=stem.with_suffix('.vram').read_bytes()
    cgram=np.frombuffer(stem.with_suffix('.cgram').read_bytes(),dtype='<u2')
    rgb=np.array([(int(c&31)*255//31,int(c>>5&31)*255//31,int(c>>10&31)*255//31) for c in cgram],np.uint8)
    width,height=struct.unpack_from('<HH',ram,0x1c800)
    assert (width,height)==(48,113)
    rink=np.zeros((680,384),np.uint8)
    for y in range(85):
        for x in range(width):
            t=struct.unpack_from('<H',ram,0x1c806+(y*width+x)*2)[0]
            off=8192+(t&1023)*32;p=tile(vram[off:off+32])
            if t&0x4000:p=p[:,::-1]
            if t&0x8000:p=p[::-1]
            rink[y*8:y*8+8,x*8:x*8+8]=p+((t>>10)&7)*16
    rink_rgb=rgb[rink][::2,::2]
    patterns=[];colors=[];numbers=[]
    for team in range(2):
        for n in [*range(1,33),534 if team==0 else 655]:
            p=sprite(rom,n);patterns.append(p);colors.append(rgb[192+team*16+p]);numbers.append(n)
    for n in (407,408):
        p=sprite(rom,n);patterns.append(p);colors.append(rgb[160+p]);numbers.append(n)
    # Fit to the real Uzebox 3:3:2 DAC, with extra weight on the small skaters.
    levels=np.array([7,7,3]);dac_rgb=np.array([(v&7,(v>>3)&7,v>>6) for v in range(256)])*255/levels
    def keys(p):
        q=np.rint(p.astype(float)*levels/255).astype(int)
        return q[...,0]|q[...,1]<<3|q[...,2]<<6
    hist=np.bincount(keys(rink_rgb).ravel(),minlength=256).astype(float)
    for p,c in zip(patterns,colors):hist+=np.bincount(keys(c)[p!=0],minlength=256)*32
    selected=[0]
    while len(selected)<15:
        distance=((dac_rgb[:,None]-dac_rgb[selected])**2).sum(axis=2).min(axis=1)
        selected.append(int(np.argmax(distance*hist)))
    palette=np.vstack((np.zeros((1,3)),dac_rgb[selected])).astype(np.uint8)
    def convert(p):
        return (((p.astype(np.int32)[:,:,None]-palette[1:].astype(np.int32))**2).sum(axis=3).argmin(axis=2)+1).astype(np.uint8)
    r=convert(rink_rgb);(out/'rink-reference.4bpp').write_bytes(((r[:,::2]<<4)|r[:,1::2]).tobytes())
    sprites=bytearray()
    for p,c in zip(patterns,colors):
        q=convert(c);q[p==0]=0
        packed=(q[:,::2]<<4)|q[:,1::2]
        # Extra transparent byte makes odd-X blitting safe without row bleed.
        sprites.extend(np.pad(packed,((0,0),(0,1))).tobytes())
    (out/'sprites.4bpp').write_bytes(sprites)
    (out/'palette.bin').write_bytes(bytes([0]+selected))
    from redraw_rink import redraw
    redraw_report=redraw(out)
    report=dict(rom_sha256=info['sha256'],capture_frame=3000,rink_redraw=redraw_report,
        source_files={suffix:hashlib.sha256(stem.with_suffix('.'+suffix).read_bytes()).hexdigest() for suffix in ('vram','wram','cgram')},
        world_width=192,world_height=340,rink_bytes=32640,sprites=len(patterns),sprite_width=24,sprite_height=24,sprite_stride=13,
        sprite_bytes=len(sprites),spi_asset_bytes=32640+len(sprites),sprite_rom_frames=numbers,
        palette_dac=[0]+selected,scope='One rink: Montreal home, Los Angeles away; standing/skating poses, two goalie poses, nets.')
    (out/'assets.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
