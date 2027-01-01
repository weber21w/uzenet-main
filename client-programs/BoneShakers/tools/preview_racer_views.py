#!/usr/bin/env python3
"""Render the actual packed sprites for art review (requires Pillow)."""
from pathlib import Path
import argparse
import re
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
SIZES = ((17, 26), (13, 20), (9, 13), (5, 8))
LABELS = ('Original rear', 'Rear right', 'Right side', 'Front right',
          'Front', 'Front left', 'Left side', 'Rear left')


def bitmap(source, name, w, h):
    body = re.search(r'\b' + name + r'\[\].*?\{(.*?)\};', source, re.S)[1]
    data = [int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]+)', body)]
    assert len(data) == ((w + 7) // 8) * h
    return [[bool(data[y * ((w + 7) // 8) + x // 8] & (128 >> (x & 7)))
             for x in range(w)] for y in range(h)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before', type=Path, help='previous RacerViews.inc for comparison')
    parser.add_argument('--distance', type=int, choices=range(4), default=0)
    parser.add_argument('--output', type=Path, default=ROOT / 'default/art-preview/skeleton-views.png')
    args = parser.parse_args()
    rows = [('Redrawn angles', (ROOT / 'RacerViews.inc').read_text())]
    if args.before:
        rows.insert(0, ('Previous angles', args.before.read_text()))
    rear = (ROOT / 'BoneShakers.inc').read_text()
    w, h = SIZES[args.distance]
    canvas = Image.new('RGB', (1152, len(rows) * 210), '#1c2028')
    draw = ImageDraw.Draw(canvas)
    for row, (label, source) in enumerate(rows):
        top = row * 210
        draw.text((10, top + 4), label, fill='white')
        for view, name in enumerate(LABELS):
            if view:
                prefix = f'racer_v{view}_d{args.distance}'
                image = bitmap(source, prefix + '_data', w, h)
                mask = bitmap(source, prefix + '_mask', w, h)
            else:
                prefix = f'frame{args.distance + 1}_1' if args.distance < 3 else 'frame4'
                image = bitmap(rear, prefix + '_vm22_data', w, h)
                mask = bitmap(rear, prefix + '_mask_vm22_data', w, h)
            tile = Image.new('RGB', (21, 28))
            for y in range(28):
                for x in range(21):
                    tile.putpixel((x, y), (146, 152, 158) if (x // 3 + y // 3) & 1 else (85, 94, 104))
            for y in range(h):
                for x in range(w):
                    point = (x + (21 - w) // 2, y + 26 - h)
                    if mask[y][x]: tile.putpixel(point, (0, 0, 0))
                    if image[y][x]: tile.putpixel(point, (255, 255, 255))
            canvas.paste(tile.resize((126, 168), Image.Resampling.NEAREST), (view * 144 + 9, top + 24))
            draw.text((view * 144 + 9, top + 194), name, fill='#c9cdd3')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(args.output)
    print(args.output)


if __name__ == '__main__':
    main()
