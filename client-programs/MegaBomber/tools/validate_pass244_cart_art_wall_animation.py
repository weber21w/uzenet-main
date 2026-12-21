#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text(); off4=(R/'data/graphics/map4/tileoffsets.inc').read_text(); off20=(R/'data/graphics/map20/tileoffsets.inc').read_text()
assert Image.open(R/'data/graphics/map20/leveltiles.png').size==(16,704)
assert '#define WALL_END WALL_START+7' in off4
assert 'MinecartAnimateOneWall();' in logic and 'never consumes gameplay/network prand() state' in logic
assert 'u8 col=(u8)(minecart_wall_rng&7)' in logic and 'u8 row=(u8)(minecart_wall_rng>>3)' in logic
assert '#define MYSTERY_PORTAL0 (SPECIAL_START+0)' in off20 and '#define MYSTERY_CART_STOP' in off20
assert 'if(++mystery_cart.portal_frame>=3) mystery_cart.portal_frame=0;' in logic
assert 'MysteryDrawPortals(mystery_cart.portal_frame);' in logic
assert 'MysteryTriggerRestingBombsAtPixel(px,py);' in logic
assert 'MysteryDebrisRender();' in (R/'render.h').read_text()
assert (R/'data/graphics/map20/packed_specialsprites.inc').read_text().count('/* packed tile ')==12
assert 'MYSTERY_PORTAL_RAM_BASE' not in logic

# Verify the first 12 generated special tiles are the three supplied portal frames
# after the same BBGGGRRR nearest-palette quantization used by the builder.
def rgb(v): return (round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3))
EX={rgb(v):v for v in range(256)}; PAL=[(v,rgb(v)) for v in range(256)]
im=Image.open(R/'data/graphics/map20/leveltiles.png').convert('RGB')
qp=[]
for c in im.getdata():
    v=EX.get(c)
    if v is None:
        rr,gg,bb=c; v=min(PAL,key=lambda q:(q[1][0]-rr)**2+(q[1][1]-gg)**2+(q[1][2]-bb)**2)[0]
    qp.append(v)
def tm(n):
    y0=n*16; out=[]
    for ty in range(2):
      for tx in range(2):
        for y in range(8):
          a=(y0+ty*8+y)*16+tx*8; out += qp[a:a+8]
    return out
expected=sum((tm(n) for n in range(34,37)),[])
got=[int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',(R/'data/graphics/map20/specialtiles.inc').read_text())][:12*64]
assert got==expected
print('PASS pass244/current: MANIC hardblock animation remains; MAP20 uses revised 3-frame flash warp and parked cart/debris behavior')
