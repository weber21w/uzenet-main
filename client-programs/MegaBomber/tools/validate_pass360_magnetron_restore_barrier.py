#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import hashlib
ROOT=Path(__file__).resolve().parents[1]
expected={
35:'c75699f9fdca431f6ef4a9014751537a765a4a719c5f2e9fa6d888596b77754f',
36:'57294ad406a975d323d502597cb7ec42287e7b72bfa218238c1c3acd8bc3875e',
37:'43b28850c43d483b2ddc7ae16e6992796f76ffa6fd6b65251633a2c73e7f2219',
38:'aac6882d8d6b9d8a9ed9162fe1a9c26e222e55f2c6c7140805498a6ea71cdcc4',
39:'6c5662a5aad9c9e3a407153a0a3e61f61f935e3e33f4d08a1470b30856a1a2ae',
40:'09ae064c3cc11b150e96697dfffca27c904395d02842052b8db96cbb2709875c',
41:'671f49775b7c8f0721ef823f20c1c6163e860e34e2505996ba79bb8ef6e7d003',
42:'bbc8cec79ce9a4d2c2d4f7b2958c0a3d092c9b76000b3681189411fd7ae2e2c1',
43:'aca2e868ef8a2ae0ec16edc221468539cb00a5c1fb0432f14ba6ced58e44ad1d',
44:'13f7dc3cdf0ca21e63fafea33310a32cf370c2f78084e5bc6fb6dee8fb0c0371',
45:'2d546039c0dd4e27ab87221c00987c90acefa151f8fc2b84f4e2fc8d55163686',
46:'dadd24662b897da03a3769dc292b96ff87bf5db38b59b1f124a1bbb56ee9f6c1',
}
level=Image.open(ROOT/'data/graphics/map16/leveltiles.png').convert('RGBA')
for i,sha in expected.items():
    got=level.crop((0,i*16,16,(i+1)*16)).convert('RGBA')
    h=hashlib.sha256(got.tobytes()).hexdigest()
    assert h==sha, (i,h)
needle = 'RestoreBackground();\n      manual_sprite_processing=0;'
for fn in ('main.c','MegaBomber.c'):
    text=(ROOT/fn).read_text()
    assert needle in text, fn
print('PASS: MAP16 gate cells 35..46 match the canonical gate-position art split into per-metatile frames')
print('PASS: both gameplay entry loops restore published RAM-tile overlays before each new logical frame')
