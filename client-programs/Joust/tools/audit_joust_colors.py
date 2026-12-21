"""Measure visible original-ROM colours using capture_7800_reference.py output.

Needs Pillow and PNG/.ram pairs. Per-frame counts do not prove that one fixed
palette fits every frame, player combination or effect. Never changes assets.
"""
import argparse
import json
from pathlib import Path
from PIL import Image
from mode13_palette import rgb332_to_rgb888, _NTSC_RGB

ROOT = Path(__file__).resolve().parents[1]


def audit(folder):
    dac = [rgb332_to_rgb888(v) for v in range(256)]
    frames = []
    for path in sorted(folder.glob('*.png')):
        colors = set(Image.open(path).convert('RGB').getdata())
        ram = path.with_suffix('.ram').read_bytes()
        candidates = set(ram[0x190:0x1a8]) | {0}
        # Recover RGB565 captures against active inks, rather than selecting
        # an unused, similar entry from the full 256-colour NTSC table.
        codes = {min(candidates, key=lambda c: (sum((a-b)**2 for a,b in
                 zip(color, _NTSC_RGB[c])), c)) for color in colors}
        hardware = {min(range(256), key=lambda v: sum((a-b)**2 for a,b in
                    zip(_NTSC_RGB[c], dac[v]))) for c in codes}
        frames.append(dict(frame=path.name, exact_capture_colors=len(colors),
                           independent_nearest_rgb332_colors=len(hardware),
                           source_codes=['%02X'%c for c in sorted(codes)],
                           rgb332=['%02X'%v for v in sorted(hardware)]))
    if not frames:
        raise ValueError('No original ROM captures found in %s' % folder)
    return dict(note='Separate per-frame counts using the full DAC gamut, not the shipping palette. These samples do not bound all waves/effects or prove that one fixed fifteen-colour palette reproduces every state exactly.', frames=frames)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--captures', type=Path, default=ROOT/'generated/7800-reference')
    parser.add_argument('--out', type=Path, default=ROOT/'generated/original_visible_color_audit.json')
    args = parser.parse_args()
    report = audit(args.captures)
    args.out.write_text(json.dumps(report, indent=2)+'\n')
    for row in report['frames']:
        print('%s: %d visible original RGB colours, %d after independent DAC rounding' %
              (row['frame'], row['exact_capture_colors'], row['independent_nearest_rgb332_colors']))
