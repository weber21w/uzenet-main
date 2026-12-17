#!/usr/bin/env python3
"""Extract the exact MECC HGR software font from Oregon Trail disk 1.

The 1985 Oregon Trail runtime carries a proportional HGR font in the hidden
MECC runtime area.  This tool deliberately extracts it from the user's original
DOS 3.3 disk image so the Uzebox port does not depend on a substitute host font.

Disk-1 raw offset $37EB corresponds to the in-memory font header at $6BEB.
Layout:
  8-byte header
  96 descriptors for ASCII $20-$7F, 5 bytes each:
      advance, top/flags, height, bitmap_offset_lo, bitmap_offset_hi
  bitmap offsets are relative to the font header.

Most glyph rows are one seven-bit byte.  Flag $20 marks the two 8-pixel-wide
glyphs ($ and *): each row is stored as [bit7, low7].
"""
from __future__ import annotations
from pathlib import Path
import argparse, hashlib, json
from PIL import Image, ImageDraw

FONT_RAW_OFFSET = 0x37EB
ASCII_FIRST = 0x20
ASCII_LAST = 0x7F
COUNT = ASCII_LAST - ASCII_FIRST + 1
EXPECTED_HEADER = bytes.fromhex('7f 20 7f 06 08 01 01 00')


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def extract(disk: bytes):
    base = FONT_RAW_OFFSET
    if disk[base:base+8] != EXPECTED_HEADER:
        raise SystemExit(
            f'font signature mismatch at raw disk offset ${base:04X}: '
            f'{disk[base:base+8].hex(" ")}')
    descs=[]
    glyphs=[]
    max_end=8+COUNT*5
    for ch in range(ASCII_FIRST,ASCII_LAST+1):
        off=base+8+(ch-ASCII_FIRST)*5
        adv,tf,h,lo,hi=disk[off:off+5]
        ptr=lo|(hi<<8)
        wide=bool(tf&0x20)
        top=tf&0x1F
        n=h*(2 if wide else 1)
        src=disk[base+ptr:base+ptr+n]
        if len(src)!=n:
            raise SystemExit(f'truncated font bitmap for ${ch:02X}')
        rows=[0]*8
        if top+h>8:
            raise SystemExit(f'font glyph ${ch:02X}: top {top} + height {h} exceeds 8')
        if wide:
            for i in range(h):
                rows[top+i]=((src[i*2]&1)<<7)|(src[i*2+1]&0x7F)
        else:
            for i in range(h): rows[top+i]=src[i]&0x7F
        descs.append(dict(ch=ch,advance=adv,top=top,height=h,wide=wide,ptr=ptr,flags=tf))
        glyphs.append(rows)
        max_end=max(max_end,ptr+n)
    return descs,glyphs,disk[base:base+max_end]


def c_array_u8(name, vals, cols=16):
    lines=[f'const uint8_t {name}[{len(vals)}] PROGMEM = {{']
    for i in range(0,len(vals),cols):
        lines.append('  '+','.join(f'0x{x:02X}' for x in vals[i:i+cols])+',')
    lines.append('};')
    return lines


def emit_c_inc(path:Path, descs, glyphs, disk_hash):
    adv=[d['advance'] for d in descs]
    rows=[v for g in glyphs for v in g]
    lines=[
        '/* AUTO-GENERATED from the original Oregon Trail Disk 1 by',
        ' * tools/extract_mecc_font.py. DO NOT EDIT.',
        f' * disk sha256: {disk_hash}',
        f' * raw disk font offset: 0x{FONT_RAW_OFFSET:04X}',
        ' * ASCII range: 0x20..0x7F',
        ' */',
        '#include <avr/pgmspace.h>',
        '#include <stdint.h>',
    ]
    lines += c_array_u8('mecc_font_advance',adv)
    lines += c_array_u8('mecc_font_rows',rows)
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text('\n'.join(lines)+'\n')


def emit_a2text_inc(path:Path, glyphs, disk_hash):
    # Fast mixed-text mode still has a fixed 7-pixel cell.  Use the exact MECC
    # row shapes and placement; only the eighth pixel of $ and * is clipped.
    lines=[
        '/* AUTO-GENERATED fixed-cell derivative of the exact MECC HGR font.',
        f' * disk sha256: {disk_hash}',
        ' * Main game UI uses the proportional renderer and retains all 8 pixels.',
        ' */',
        '.section .progmem.data,"a",@progbits',
        '.balign 256',
        '.global a2text_font_planes',
        'a2text_font_planes:',
    ]
    for gy in range(8):
        vals=[]
        for tile in range(256):
            ch=tile&0x7F
            if ASCII_FIRST<=ch<=ASCII_LAST:
                row=glyphs[ch-ASCII_FIRST][gy]&0x7F
            else:
                row=0
            vals.append(row|(tile&0x80))
        lines.append(f'/* MECC glyph scanline {gy} */')
        for i in range(0,256,16):
            lines.append('    .byte '+','.join(f'0x{x:02x}' for x in vals[i:i+16]))
    lines += [
        'a2text_font_planes_end:',
        '    .if (a2text_font_planes_end-a2text_font_planes) != 2048',
        '    .error "a2text_font_planes must be exactly 2048 bytes"',
        '    .endif',''
    ]
    path.parent.mkdir(parents=True,exist_ok=True)
    path.write_text('\n'.join(lines))


def specimen(path:Path, descs, glyphs):
    scale=4
    samples=['ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789',
             'abcdefghijklmnopqrstuvwxyz.,:;!?-+/()$*',
             'The Oregon Trail',
             'What is your choice?']
    # proportional layout, HSP=2 just like MENU line 140
    widths=[]
    for s in samples:
        w=0
        for c in s:
            ch=ord(c)&0x7F
            adv=descs[ch-ASCII_FIRST]['advance'] if ASCII_FIRST<=ch<=ASCII_LAST else 6
            w+=adv+2
        widths.append(max(1,w-2))
    im=Image.new('RGB',((max(widths)+8)*scale,(len(samples)*12+8)*scale),(0,0,0))
    px=im.load()
    y=4
    for s in samples:
        x=4
        for c in s:
            ch=ord(c)&0x7F
            if not ASCII_FIRST<=ch<=ASCII_LAST:
                x+=8; continue
            g=glyphs[ch-ASCII_FIRST]
            for gy,row in enumerate(g):
                for gx in range(8):
                    if row&(1<<gx):
                        for sy in range(scale):
                            for sx in range(scale):
                                px[(x+gx)*scale+sx,(y+gy)*scale+sy]=(255,255,255)
            x+=descs[ch-ASCII_FIRST]['advance']+2
        y+=12
    path.parent.mkdir(parents=True,exist_ok=True)
    im.save(path)


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('disk1',type=Path)
    ap.add_argument('outdir',type=Path)
    ap.add_argument('--c-inc',type=Path,default=None)
    ap.add_argument('--a2text-inc',type=Path,default=None)
    a=ap.parse_args()
    disk=a.disk1.read_bytes()
    if len(disk)!=143360:
        raise SystemExit(f'{a.disk1}: expected a 143360-byte DOS 3.3 image')
    descs,glyphs,raw=extract(disk)
    dh=sha256(disk)
    a.outdir.mkdir(parents=True,exist_ok=True)
    c_inc=a.c_inc or (a.outdir/'mecc_font.inc')
    txt_inc=a.a2text_inc
    emit_c_inc(c_inc,descs,glyphs,dh)
    if txt_inc: emit_a2text_inc(txt_inc,glyphs,dh)
    specimen(a.outdir/'MECC_FONT_SPECIMEN.png',descs,glyphs)
    manifest={
        'source':str(a.disk1), 'disk_sha256':dh,
        'raw_disk_offset':FONT_RAW_OFFSET, 'memory_address':0x6BEB,
        'header':EXPECTED_HEADER.hex(), 'ascii_first':ASCII_FIRST,
        'ascii_last':ASCII_LAST, 'glyph_count':COUNT,
        'font_raw_bytes':len(raw),
        'wide_glyphs':[chr(d['ch']) for d in descs if d['wide']],
        'descriptors':descs,
    }
    (a.outdir/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    (a.outdir/'MECC_FONT_RAW.bin').write_bytes(raw)
    print(f'MECC font: ASCII ${ASCII_FIRST:02X}-${ASCII_LAST:02X}, {COUNT} glyphs')
    print(f'font header/raw disk offset: $6BEB / ${FONT_RAW_OFFSET:04X}')
    print(f'font bytes through final glyph: {len(raw)}')
    print(f'wide 8-pixel glyphs: {manifest["wide_glyphs"]}')
    print(c_inc)
    if txt_inc: print(txt_inc)

if __name__=='__main__': main()
