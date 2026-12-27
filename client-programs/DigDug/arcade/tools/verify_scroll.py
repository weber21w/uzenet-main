#!/usr/bin/env python3
"""Verify actual raster scrolling: every one-pixel camera step shifts two PNG rows."""
from pathlib import Path
from PIL import Image
root=Path(__file__).resolve().parents[1]
images=[Image.open(root/f'default/camera-{y}.png').convert('RGB') for y in range(81)]
width,height=images[0].size
assert all(im.size==(width,height) for im in images)
origins=[]
for top in range(height-416+1):
    good=True
    for camera in range(1,81):
        old=images[camera-1].crop((0,top+2,width,top+416)).tobytes()
        new=images[camera].crop((0,top,width,top+414)).tobytes()
        if old!=new:good=False;break
    if good:origins.append(top)
assert origins, 'Raster does not scroll exactly one native line across all camera positions'
print(f'Raster scrolling: PASS (81 PNGs, all 80 fine/coarse steps, complete overlapping RGB rows, viewport origin {origins})')
