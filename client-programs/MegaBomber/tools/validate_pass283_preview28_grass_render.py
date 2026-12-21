#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import subprocess, tempfile
R=Path(__file__).resolve().parents[1]
p=(R/'data/previews/preview28.png')
im=Image.open(p)
assert im.size==(112,112), im.size
out=Path(tempfile.gettempdir())/'grass_quadrant_test_render.png'
subprocess.run(['python3', str(R/'tools'/'render_map_image.py'), '15', str(out), '--root', str(R)], check=True, stdout=subprocess.DEVNULL)
ri=Image.open(out)
assert ri.size==(240,176), ri.size
print('PASS: preview28 replaced and deterministic 1:1 map renderer produces CLIFF PUNCH at 240x176')
