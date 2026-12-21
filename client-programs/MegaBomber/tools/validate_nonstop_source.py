#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
p=Path(__file__).resolve().parents[1]/'data/graphics/map17/leveltiles.png'
im=Image.open(p)
assert im.size==(16,704), im.size
assert im.height%16==0 and im.width==16
print(f'PASS: NONSTOP source {im.size[0]}x{im.size[1]}, {im.height//16} 16x16 cells')
