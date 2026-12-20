#!/usr/bin/env python3
from pathlib import Path
import sys
from PIL import Image
TRANS=(255,0,212)
W=H=16
def q(v,levels): return int(round(v*levels/255.0))
def enc(rgb):
    r,g,b=rgb
    return (q(b,3)<<6)|(q(g,7)<<3)|q(r,7)
def fmt(data,per=16):
    return "\n".join("    "+",".join(f"0x{x:02x}" for x in data[i:i+per])+"," for i in range(0,len(data),per))
def main():
    src=Path(sys.argv[1] if len(sys.argv)>1 else "assets/test_sprite.png")
    out_c=Path(sys.argv[2] if len(sys.argv)>2 else "assets/test_sprite.c")
    out_h=Path(sys.argv[3] if len(sys.argv)>3 else "assets/test_sprite.h")
    im=Image.open(src).convert("RGB")
    if im.size!=(W,H):
        raise SystemExit(f"expected {W}x{H}, got {im.size}")
    pixels=[]; mask=[]
    for y in range(H):
        for x in range(W):
            c=im.getpixel((x,y))
            pixels.append(0 if c==TRANS else enc(c))
    for y in range(H):
        for bx in range(2):
            m=0
            for b in range(8):
                if im.getpixel((bx*8+b,y))!=TRANS:
                    m|=1<<(7-b)
            mask.append(m)
    out_h.write_text(
        '#ifndef RCPROAM_TEST_SPRITE_ASSET_H\n#define RCPROAM_TEST_SPRITE_ASSET_H\n\n'
        '#include <stdint.h>\n#include <avr/pgmspace.h>\n\n'
        f'#define RCPROAM_TEST_SPRITE_W {W}u\n#define RCPROAM_TEST_SPRITE_H {H}u\n'
        f'#define RCPROAM_TEST_SPRITE_MASK_BYTES {len(mask)}u\n\n'
        'extern const uint8_t rcproam_test_sprite_pixels[RCPROAM_TEST_SPRITE_W*RCPROAM_TEST_SPRITE_H] PROGMEM;\n'
        'extern const uint8_t rcproam_test_sprite_mask[RCPROAM_TEST_SPRITE_MASK_BYTES] PROGMEM;\n\n#endif\n')
    out_c.write_text('#include "test_sprite.h"\n\nconst uint8_t rcproam_test_sprite_pixels[RCPROAM_TEST_SPRITE_W*RCPROAM_TEST_SPRITE_H] PROGMEM={\n'+fmt(pixels)+'\n};\n\nconst uint8_t rcproam_test_sprite_mask[RCPROAM_TEST_SPRITE_MASK_BYTES] PROGMEM={\n'+fmt(mask)+'\n};\n')
    print(f"opaque pixels: {sum(bin(x).count('1') for x in mask)}/{W*H}")
if __name__=='__main__': main()
