#!/usr/bin/env python3
"""Decode MECC Oregon Trail .PCK full-screen Apple II HGR images.

Reverse engineered from the game's &DUN implementation at $87D4/$8826.
The decompressed stream is 40 HGR byte-columns x 192 rows (column-major),
for exactly 7680 bytes.

Tokens:
  $00-$3F: copy next token+1 literal bytes
  $40-$7F: repeat next byte (token&$3F)+1 times
  $80-$BF: repeat next two-byte pair (token&$3F)+1 times
  $C0:     end stream
  $C1-$FF: repeat next two-byte pair (token&$3F)+1 times
"""
from pathlib import Path
from PIL import Image
import argparse

PALETTE={
    'black':(0,0,0),'white':(255,255,255),
    'purple':(196,64,255),'green':(32,220,80),
    'blue':(40,110,255),'orange':(255,130,20),
}

def decode_pck(data: bytes):
    out=bytearray(); i=0
    while i < len(data):
        token=data[i]; i+=1
        if token <= 0x3f:
            n=token+1
            if i+n > len(data):
                raise ValueError('truncated literal run')
            out += data[i:i+n]; i+=n
            continue
        if token == 0xc0:
            return bytes(out), i
        n=(token & 0x3f)+1
        if token < 0x80:
            if i >= len(data): raise ValueError('truncated byte run')
            out += bytes([data[i]])*n; i+=1
        else:
            if i+2 > len(data): raise ValueError('truncated pair run')
            pair=data[i:i+2]; i+=2
            out += pair*n
    raise ValueError('PCK stream has no $C0 terminator')

def colmajor_to_rowmajor(data, wb=40, h=192):
    if len(data)!=wb*h:
        raise ValueError(f'expected {wb*h} decompressed bytes, got {len(data)}')
    return bytes(data[xb*h+y] for y in range(h) for xb in range(wb))

def hgr_rgb(data, wb=40, h=192):
    if len(data)!=wb*h:
        raise ValueError(f'expected {wb*h} decompressed bytes, got {len(data)}')
    W=wb*7
    im=Image.new('RGB',(W,h),PALETTE['black']); pix=im.load()
    for y in range(h):
        row=[data[xb*h+y] for xb in range(wb)]
        bits=[]; phases=[]
        for v in row:
            ph=(v>>7)&1
            for k in range(7):
                bits.append((v>>k)&1); phases.append(ph)
        for x,on in enumerate(bits):
            if not on: continue
            left=x>0 and bits[x-1]
            right=x+1<W and bits[x+1]
            if left or right:
                c='white'
            elif phases[x]==0:
                c='purple' if (x&1)==0 else 'green'
            else:
                c='blue' if (x&1)==0 else 'orange'
            pix[x,y]=PALETTE[c]
    return im

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('pck')
    ap.add_argument('out',help='output basename or directory')
    ap.add_argument('--scale',type=int,default=1)
    a=ap.parse_args()
    src=Path(a.pck); dst=Path(a.out)
    if dst.exists() and dst.is_dir(): base=dst/src.stem
    elif dst.suffix: base=dst.with_suffix('')
    else: base=dst
    base.parent.mkdir(parents=True,exist_ok=True)
    packed=src.read_bytes(); raw,used=decode_pck(packed)
    if len(raw)!=7680:
        raise SystemExit(f'decoded {len(raw)} bytes; expected 7680')
    row=colmajor_to_rowmajor(raw)
    base.with_suffix('.hgrcol').write_bytes(raw)
    base.with_suffix('.hgrrow').write_bytes(row)
    im=hgr_rgb(raw)
    if a.scale!=1:
        im=im.resize((im.width*a.scale,im.height*a.scale),Image.Resampling.NEAREST)
    im.save(base.with_suffix('.png'))
    print(f'{src.name}: {len(packed)} packed -> {len(raw)} HGR bytes; terminator at {used-1}, trailing {len(packed)-used} byte(s)')
    print(base.with_suffix('.png'))

if __name__=='__main__': main()
