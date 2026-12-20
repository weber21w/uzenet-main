#!/usr/bin/env python3
"""Build startup picture appended to the single padded browser cartridge."""
import argparse
from pathlib import Path
PALETTE = bytes((0, 255, 7, 56, 192, 63, 248, 199))
def pack_pixels(pixels):
    out = bytearray()
    for x in range(0, len(pixels), 8):
        a,b,c,d,e,f,g,h = pixels[x:x+8]
        out.extend((((g>>2)<<7)|(a<<4)|((g>>1&1)<<3)|b,
                    ((g&1)<<7)|(c<<4)|((h>>2)<<3)|d,
                    ((h&2)<<6)|(e<<4)|((h&1)<<3)|f))
    return out
def build():
    header = bytearray(512)
    header[:8] = b'UZBRAS01'; header[8] = 64; header[16:24] = PALETTE
    title = b'Uzenet Browser / Mode 748'
    header[32:32+len(title)] = title
    image = bytearray()
    for y in range(64):
        row = []
        for x in range(192):
            color = 4 if y < 37 else 6
            if ((x-143)*3)**2 + ((y-20)*2)**2 < 27**2: color = 5
            ridge = 29 + abs((x % 70)-35)//3
            if y > ridge and y < 47: color = 3 if x < 110 else 0
            if y >= 47: color = 4 if (y+x//12) % 8 < 2 else 6
            if y < 20 and (x*13+y*37) % 227 == 0: color = 1
            row.append(color)
        image.extend(pack_pixels(row))
    return bytes(header + image)
if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args(); data = build()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if not args.output.exists() or args.output.read_bytes() != data:
        args.output.write_bytes(data)
