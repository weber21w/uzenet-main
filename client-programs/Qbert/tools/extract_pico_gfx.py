#!/usr/bin/env python3
"""Extract just the 8 KiB graphics bank from a user-provided PICO-8 PNG cart."""
import argparse, hashlib, json
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
def extract(path):
    with Image.open(path) as source:
        if source.size!=(160,205):raise ValueError('Expected a 160x205 PICO-8 PNG cartridge')
        rgba=source.convert('RGBA')
        memory=bytes(((a&3)<<6)|((r&3)<<4)|((g&3)<<2)|(b&3) for r,g,b,a in rgba.getdata())
    return memory[:0x2000]
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cartridge',type=Path)
    args=parser.parse_args();gfx=extract(args.cartridge)
    out=ROOT/'reference';out.mkdir(exist_ok=True)
    (out/'qbert08-gfx.bin').write_bytes(gfx)
    report=dict(source_filename=args.cartridge.name,author='Paul Hammond (pahammond)',
        source_url='https://www.lexaloffle.com/bbs/?pid=qbert08',
        license='CC BY-NC-SA 4.0 (as listed by the author)',
        source_sha256=hashlib.sha256(args.cartridge.read_bytes()).hexdigest(),
        gfx_sha256=hashlib.sha256(gfx).hexdigest(),extracted_bytes=len(gfx),png_size=[160,205])
    (out/'graphics-source.json').write_text(json.dumps(report,indent=2)+'\n')
    print('Extracted graphics only:',len(gfx),'bytes')
