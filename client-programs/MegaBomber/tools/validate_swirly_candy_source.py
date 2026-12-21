#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
p=Path(__file__).resolve().parents[1]/'data/graphics/map18/leveltiles.png'
im=Image.open(p)
assert im.size==(16,608), f'unexpected Swirly Candy source size {im.size}'
assert im.height%16==0 and im.height//16==38
# Source frames 2..7 are the six 16x16 soft-block destruction stages supplied
# for the MAP17 tileset. Keep them independent from the five-stage
# layouts of MAP0..14.
frames=[im.crop((0,i*16,16,(i+1)*16)).tobytes() for i in range(38)]
assert len({frames[i] for i in range(2,8)})==6, 'soft-block destruction frames 2..7 are not six unique stages'
print('PASS: Swirly Candy source is 38x16x16 frames with six unique soft-block destruction stages')
