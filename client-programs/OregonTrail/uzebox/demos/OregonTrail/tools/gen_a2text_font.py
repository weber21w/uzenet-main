#!/usr/bin/env python3
"""Generate a compact 7x8 ASCII test font for the mixed text renderer.

The generated flash table is arranged by scanline, not by character:
8 planes * 256 entries. Low 7 bits are the glyph row and bit 7 mirrors the
style bit of the input tile byte. This layout lets the cycle-critical renderer
turn one SRAM tile byte into one 7-pixel/style code with a single LPM.

This is a bring-up font, not yet a claim of Apple-II ROM-font fidelity. The
runtime format is final; the bitmap table can be replaced independently later.
"""
from pathlib import Path
import argparse
from PIL import Image, ImageDraw, ImageFont

FONT_PATH='/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'


def glyph_rows(ch:int):
    if ch < 32 or ch == 127:
        return [0]*8
    # Rasterize large, then reduce to a deliberately chunky 6x7 bitmap inside
    # the 7x8 cell. This gives a much cleaner bring-up font than trying to draw
    # the vector font directly at 8 pixels high.
    font=ImageFont.truetype(FONT_PATH,32)
    src=Image.new('L',(40,40),0)
    d=ImageDraw.Draw(src)
    bbox=d.textbbox((0,0),chr(ch),font=font)
    d.text((-bbox[0],-bbox[1]),chr(ch),font=font,fill=255)
    bb=src.getbbox()
    out=Image.new('1',(7,8),0)
    if bb:
        crop=src.crop(bb)
        scale=min(6.0/crop.width,7.0/crop.height)
        nw=max(1,round(crop.width*scale)); nh=max(1,round(crop.height*scale))
        small=crop.resize((nw,nh),Image.Resampling.LANCZOS)
        mask=small.point(lambda v: 255 if v>=95 else 0,'1')
        out.paste(mask,((7-nw)//2,(8-nh)//2))
    rows=[]
    for yy in range(8):
        v=0
        for x in range(7):
            if out.getpixel((x,yy)):
                v |= 1<<x
        rows.append(v)
    return rows


def generate_inc(path:Path):
    glyphs=[glyph_rows(c) for c in range(128)]
    lines=[
        '/* AUTO-GENERATED 7x8 bring-up font. See tools/gen_a2text_font.py. */',
        '.section .progmem.data,"a",@progbits',
        '.balign 256',
        '.global a2text_font_planes',
        'a2text_font_planes:',
    ]
    for row in range(8):
        lines.append(f'/* glyph scanline {row} */')
        vals=[]
        for tile in range(256):
            v=glyphs[tile & 0x7f][row] | (tile & 0x80)
            vals.append(v)
        for i in range(0,256,16):
            lines.append('    .byte ' + ','.join(f'0x{x:02x}' for x in vals[i:i+16]))
    lines += [
        'a2text_font_planes_end:',
        '    .if (a2text_font_planes_end-a2text_font_planes) != 2048',
        '    .error "a2text_font_planes must be exactly 2048 bytes"',
        '    .endif',
        '',
    ]
    path.write_text('\n'.join(lines))


def preview(path:Path):
    glyphs=[glyph_rows(c) for c in range(128)]
    sample='ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789\nabcdefghijklmnopqrstuvwxyz.,:;!?-+/()$'
    lines=sample.splitlines(); scale=4
    im=Image.new('RGB',(max(map(len,lines))*7*scale,len(lines)*8*scale),(0,0,0))
    px=im.load()
    for ly,s in enumerate(lines):
        for cx,ch in enumerate(s):
            rows=glyphs[ord(ch)&0x7f]
            for y,v in enumerate(rows):
                for x in range(7):
                    if (v>>x)&1:
                        for sy in range(scale):
                            for sx in range(scale):
                                px[(cx*7+x)*scale+sx,(ly*8+y)*scale+sy]=(255,255,255)
    path.parent.mkdir(parents=True,exist_ok=True); im.save(path)


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('output', nargs='?', default='videoModeApple2/a2text_font.inc')
    ap.add_argument('--preview')
    a=ap.parse_args(); p=Path(a.output); p.parent.mkdir(parents=True,exist_ok=True)
    generate_inc(p)
    if a.preview: preview(Path(a.preview))
    print(p); print('font bytes: 2048 (8 scanlines * 256 styled glyph entries)')

if __name__=='__main__': main()
