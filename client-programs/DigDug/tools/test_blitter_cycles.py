#!/usr/bin/env python3
"""Execute both actual AVR routines against a pixel reference and time them."""
from pathlib import Path
from blitter_runner import BlitterRunner, validate_runner, complete_sprite_cycles, load_validation, metrics
from build_graphics_inc import extract_values
from mode13_sprite_atlas import build_corrected_sprite_tiles
from blit_codec import encode, decode
import json

root = Path(__file__).resolve().parents[1]
validation = load_validation(root)
assert decode(encode(range(256))) == list(range(256))
source, _, _ = build_corrected_sprite_tiles(root/'data/graphics',
    extract_values(root/'data/graphics/ddsprites.inc', 'sprite_tiles'))
samples = [bytes(source[n*32:(n+1)*32]) for n in (0, 7, 48, 96, 160, 234)]
destination = bytes([validation.STD_TO_EXT[0x34]])*32
report = {}
for name, fmt in (('blitter', 'standard'), ('blitter_turbo', 'fast')):
    runner = BlitterRunner(root/f'kernel_local/{name}.s', fmt, validation)
    cases = validate_runner(runner, validation, 1)
    totals = []
    for tile in samples:
        for dx in range(8):
            for dy in range(8):
                for flip in (False, True):
                    totals.append(complete_sprite_cycles(runner, tile, dx, dy, flip, False, destination))
    report[name] = {'pixel_cases': cases, 'whole_8x8_cycles': metrics(totals)}
assert report['blitter_turbo']['whole_8x8_cycles']['mean'] < report['blitter']['whole_8x8_cycles']['mean']
(root/'default/blitter-cycles.json').write_text(json.dumps(report, indent=2)+'\n')
print('AVR blitter pixel/cycle verification: PASS ' + json.dumps(report))
