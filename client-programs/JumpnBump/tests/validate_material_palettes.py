"""Validate the aligned lookup contract and reconstruct every rabbit pixel."""
from pathlib import Path
import re
from PIL import Image
root=Path(__file__).resolve().parents[1]
source=(root/'data/mode18_sprites.inc').read_text()
def array(name):
    match=re.search(rf'\b{name}\s*\[[^]]*\]\s*PROGMEM\s*=\s*\{{(.*?)\}};',source,re.S)
    assert match,name
    return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]{2})',match[1])]
pixels=array('jnb_m18_player_pixels');masks=array('jnb_m18_player_masks')
palette=array('jnb_m18_material_palettes_flash')
assert len(pixels)==2304 and len(masks)==288 and len(palette)==64
assert max(pixels)<16
declaration='__attribute__((aligned(16))) jnb_m18_material_palettes_flash'
assert declaration in source and declaration in (root/'tools/build_assets.py').read_text()
image=Image.open(root/'data/resources/png/sprites.png').convert('RGBA')
for color in range(4):
    for frame in range(9):
        for y in range(16):
            at=(frame*16+y)*2;mask=(masks[at]<<8)|masks[at+1]
            for x in range(16):
                r,g,b,a=image.getpixel((x,(color*9+frame)*16+y))
                rgb=((b>>6)<<6)|((g>>5)<<3)|(r>>5)
                opaque=a>=128 and rgb not in (0xc7,0xcf)
                material=pixels[(frame*16+y)*16+x]
                assert bool(mask&(0x8000>>x))==opaque
                assert (palette[color*16+material] if material else 0)==(rgb if opaque else 0)
print('PASS 9216 original sprite pixels; aligned palette declaration/generator and four-bit IDs')
