#!/usr/bin/env python3
"""Build startup/menu graphics taken directly from FIRST.IMA.

Text is no longer rasterized with a host TrueType font. Runtime UI text comes
from the exact proportional MECC HGR font extracted by extract_mecc_font.py.
"""
from pathlib import Path
import argparse, sys
from PIL import Image

sys.path.insert(0, str(Path(__file__).parent))
import a2hgr_tool as hgr
from mecc_ima_preview import parse_ima, unpack_bitmap
from build_store_art import shifted_rows

W=280
def build_strip(first:Path,index:int,x:int,height:int)->bytes:
    record=next(r for i,_,_,r in parse_ima(first) if i==index)
    width,source_height,col=unpack_bitmap(record)
    if source_height!=height: raise ValueError('unexpected FIRST image height')
    shifted=shifted_rows(width,height,col,x);span=width+bool(x%7)
    result=bytearray(40*height);left=x//7
    for y in range(height):
        count=min(span,40-left)
        result[y*40+left:y*40+left+count]=shifted[y*span:y*span+count]
    return bytes(result)

def emit_inc(path:Path, arrays):
    lines=['/* AUTO-GENERATED from original FIRST.IMA -- do not edit. */','#include <avr/pgmspace.h>']
    for name,data in arrays:
        lines.append(f'const uint8_t {name}[{len(data)}] PROGMEM = {{')
        for i in range(0,len(data),16): lines.append('  '+','.join(f'0x{x:02X}' for x in data[i:i+16])+',')
        lines.append('};')
    path.write_text('\n'.join(lines)+'\n')

def preview_hgr(data,path,height,scale=3):
    linear=data+bytes((192-height)*40)
    im=Image.frombytes('RGB',(W,192),hgr.render_rgb(linear,exact_boundary=False)).crop((0,0,W,height))
    im.resize((W*scale,height*scale),Image.Resampling.NEAREST).save(path)

def main():
    ap=argparse.ArgumentParser(); ap.add_argument('first_ima',type=Path); ap.add_argument('outdir',type=Path)
    a=ap.parse_args(); a.outdir.mkdir(parents=True,exist_ok=True)
    # BASIC MENU uses one-based IMAGE2/3/5; Python record indices are zero-based.
    # Preserve source HGR bits/phase directly; never encode a rendered RGB image.
    title_strip=build_strip(a.first_ima,1,1,24)
    flourish_strip=build_strip(a.first_ima,2,8,14)
    top_ten_strip=build_strip(a.first_ima,4,55,12)
    for stale in ('MECC_TITLE.hgr','MECC_TITLE.png'):
        q=a.outdir/stale
        if q.exists(): q.unlink()
    (a.outdir/'FIRST_TITLE_STRIP.hgr').write_bytes(title_strip)
    (a.outdir/'FIRST_FLOURISH_STRIP.hgr').write_bytes(flourish_strip)
    (a.outdir/'FIRST_TOP_TEN_STRIP.hgr').write_bytes(top_ten_strip)
    emit_inc(a.outdir/'startup_assets.inc',[
        ('first_title_strip_hgr',title_strip),('first_flourish_strip_hgr',flourish_strip),
        ('first_top_ten_strip_hgr',top_ten_strip)])
    preview_hgr(title_strip,a.outdir/'FIRST_TITLE_STRIP.png',24)
    preview_hgr(flourish_strip,a.outdir/'FIRST_FLOURISH_STRIP.png',14)
    preview_hgr(top_ten_strip,a.outdir/'FIRST_TOP_TEN_STRIP.png',12)
    print('FIRST title/flourish/Top Ten strips:',len(title_strip),len(flourish_strip),len(top_ten_strip))
    print('Host TrueType font dependency: none')

if __name__=='__main__': main()
