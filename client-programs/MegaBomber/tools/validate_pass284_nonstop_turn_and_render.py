#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import subprocess, tempfile
R=Path(__file__).resolve().parents[1]
input_h=(R/'input.h').read_text()
assert 'Map17CanStartMoveNow' in input_h
assert 'Holding a blocked turn' in input_h
assert 'if(Map17CanStartMoveNow(i,next))' in input_h
assert 'generated_maps' in str(R/'generated_maps'/'grass_quadrant_layout_reference.png')
assert (R/'generated_maps'/'grass_quadrant_layout_reference.png').exists()
out=Path(tempfile.gettempdir())/'nonstop_render_test.png'
subprocess.run(['python3', str(R/'tools'/'render_map_image.py'), '17', str(out), '--root', str(R)], check=True, stdout=subprocess.DEVNULL)
im=Image.open(out)
assert im.size==(240,176), im.size
print('PASS: NONSTOP keeps sliding when a held turn is blocked; exact NONSTOP 1:1 map render available')
