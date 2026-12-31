"""Prepare editable native enemy atlases with pose-aware pixel reductions.

This authoring step is explicit; ordinary builds never regenerate a PNG. The
ROM's sprite descriptors identify military actors and shared civilian pieces.
Small soldiers receive the approved rifleman clusters, adapted to their actual
piece layouts. Larger soldiers/vehicles retain their silhouettes with flat
material clusters, selective shadows and hard edges instead of point samples.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageOps
from extract_assets import ROOT
from graphics import FORMS, rgb, sprite_origin
from native_redraw import piece, apply_rifleman, correspondence

COUNTS = (37, 36, 36, 34, 16, 16, 34)
MILITARY = ((0, 1, 2, 3, 4, 6, 7), (0, 1, 2, 3, 4),
            (0, 1, 2, 3, 4, 5, 6, 7), (0, 1, 2, 3, 4, 5, 6),
            (0, 1, 2, 3, 4, 5, 8), (0, 1, 2, 3, 5),
            (0, 1, 2, 3, 4, 5, 6, 7))
SPECIAL = {1: (8,), 5: (7,)}
VEHICLES = ((3, 4), (2, 3), (4, 5), (3, 4), (5,), (2, 3), (7,))
PROTECTED = ((5, 8), (5, 6, 7, 9, 10), (8, 9, 10, 11), (7,),
             (6, 7, 9), (4, 6), (8,))
COLORS = {'K': (0, 0, 0, 255), 'D': (0, 85, 0, 255),
          'G': (85, 170, 0, 255), 'S': (255, 170, 85, 255),
          'B': (170, 85, 0, 255), '.': (0, 0, 0, 0)}


def poses(rom, stage, kind):
    word = lambda at: int.from_bytes(rom[at:at + 2], 'little')
    table = word(0x8038 + stage * 2)
    arrays = [word(table + k * 2) for k in range(12)]
    boundaries = sorted(set(arrays + [word(a + i * 2) for a in arrays for i in range(16)]))
    start = arrays[kind]
    count_table = word(0x801c + stage * 2)
    count_arrays = [word(count_table + k * 2) for k in range(12)]
    counts = count_arrays[kind]
    count_end = min(b for b in count_arrays + [word(0x8046 + stage * 2)] if b > counts)
    end = min(min(b for b in boundaries if b > start), start + (count_end - counts) * 4)
    assert (end - start) % 2 == 0 and 0 < end - start <= 64, (stage, kind, hex(start), hex(end))
    result = []
    for frame in range((end - start) // 2):
        at = word(start + frame * 2)
        count = rom[counts + frame // 2]
        assert 0 < count <= 24, (stage, kind, frame, count)
        triples = [list(rom[at + i * 3:at + i * 3 + 3]) for i in range(count)]
        assert all(len(t) == 3 for t in triples)
        result.append(triples)
    return result


def used(rom, stage, kinds):
    return {tile // 2 for kind in kinds for pose in poses(rom, stage, kind)
            for _, _, tile in pose}


def role(pixel):
    r, g, b, a = pixel
    if not a:
        return '.'
    if max(r, g, b) == 0:
        return 'K'
    if r == g == 255 and b == 0:
        return 'Y'
    if g > r and g > b:
        return 'G'
    if r >= 170 and g >= 85 and b < r:
        return 'S'
    if r > g and r > b:
        return 'R'
    return 'M' if max(r, g, b) - min(r, g, b) <= 16 else 'C'


def native_color(pixel, palette, vehicle=False):
    if not pixel[3]:
        return (0, 0, 0, 0)
    r, g, b, _ = pixel
    candidates = list(range(1 if vehicle else 3, 16))
    if r == g == 255 and not b:
        candidates = [2]
    elif r == g == b == 255:
        candidates = [1]
    elif r == g == b:
        candidates = [i for i in [1, *candidates] if max(rgb(palette[i])) - min(rgb(palette[i])) <= 30]
    elif role(pixel) == 'S' and not vehicle:
        candidates = [i for i in candidates if rgb(palette[i])[0] > rgb(palette[i])[1]
                      and rgb(palette[i])[0] > rgb(palette[i])[2]]
    assert candidates
    index = min(candidates, key=lambda i: sum((a - b) ** 2 for a, b in zip(pixel[:3], rgb(palette[i]))))
    return (*rgb(palette[index]), 255)


def reduce_piece(source, palette, vehicle=False):
    image = Image.new('RGBA', (4, 8))
    materials = {}
    for y in range(8):
        for x in range(4):
            pixels = [source.getpixel((x * 2 + dx, y * 2 + dy)) for dy in range(2) for dx in range(2)]
            opaque = [p for p in pixels if p[3]]
            # Retain thin gun barrels/antennae; isolated source fringes vanish.
            if len(opaque) < 2:
                if not opaque or role(opaque[0]) not in ('K', 'M'):
                    continue
                sx, sy = x * 2 + 1, y * 2 + 1
                if sum(source.getpixel((xx, yy))[3] > 0 for xx, yy in
                       ((max(0, sx - 2), sy), (min(7, sx + 2), sy),
                        (sx, max(0, sy - 2)), (sx, min(15, sy + 2)))) < 2:
                    continue
            counts = Counter(role(p) for p in opaque)
            material = max(counts, key=lambda c: (counts[c], c != 'K', c == 'S'))
            pixels = [p for p in opaque if role(p) == material]
            if material == 'G':
                dark = sum(p[1] <= 85 for p in pixels) * 2 >= len(pixels)
                color = COLORS['D' if dark else 'G']
            elif material == 'S':
                color = Counter(pixels).most_common(1)[0][0] if vehicle else COLORS['S' if any(p[0] == 255 for p in pixels) else 'B']
            elif material == 'M':
                light = sum(max(p[:3]) for p in pixels) / len(pixels)
                level = 255 if light > 222 else 170 if light >= 128 else 85
                color = (level, level, level, 255)
            else:
                color = Counter(pixels).most_common(1)[0][0]
            image.putpixel((x, y), native_color(color, palette, vehicle))
            materials[x, y] = material
    # Merge isolated shade specks within one material, retaining silhouettes,
    # single-pixel skin features and narrow weapon details.
    result = image.copy()
    for (x, y), material in materials.items():
        if material not in ('G', 'M'):
            continue
        neighbors = [image.getpixel((xx, yy)) for xx, yy in
                     ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1))
                     if materials.get((xx, yy)) == material]
        if len(neighbors) >= 3 and image.getpixel((x, y)) not in neighbors:
            color, count = Counter(neighbors).most_common(1)[0]
            if count >= 3:
                result.putpixel((x, y), color)
    return result


def helicopter_pieces(source, palette, indices):
    """One readable 16x16 cabin, shared by every matching helicopter family."""
    reference = Image.open(ROOT / 'assets/graphics/source/stage-0-normal.png').convert('RGBA')
    halves = ('.....KKK', '....KOOO', '...KWWWK', '...KYWYK',
              '..KWWWWK', '..KWWWWK', '..KOOOOO', '..KOOOKK',
              '..KOOKKK', '..KOOOKK', '..KOOOOK', '..KOOOOK',
              '.DKOOOOO', 'DKKOOOOO', 'DK.KOOOO', 'KK..KKKK')
    colors = {'.': (0,0,0,0), 'K': (0,0,0,255), 'O': (170,85,0,255),
              'W': (255,255,255,255), 'Y': (255,255,0,255), 'D': (85,85,85,255)}
    cabin = Image.new('RGBA', (16,16))
    for y, half in enumerate(halves):
        for x, c in enumerate(half + half[::-1]):
            cabin.putpixel((x,y), native_color(colors[c], palette, True))
    found = []
    for target in sorted(indices):
        high = piece(source, target, 2)
        candidates = [(n, flip) for n in range(8) for flip in (False, True)
                      if correspondence(ImageOps.mirror(piece(reference, 85+n, 2)) if flip
                                        else piece(reference, 85+n, 2), high) is not None]
        if len(candidates) == 1:
            found.append((target, *candidates[0]))
    if {n for _, n, _ in found} != set(range(8)):
        return {}
    result = {}
    for target, n, flip in found:
        replacement = cabin.crop((n%4*4, n//4*8, n%4*4+4, n//4*8+8))
        result[target] = ImageOps.mirror(replacement) if flip else replacement
    return result


def soldier_pieces(stage, palette):
    art = Image.open(ROOT / 'assets/graphics/redraw/rifleman.png').convert('RGBA')
    result = {}
    if stage in (2, 6):
        result = {n: piece(art, n) for n in range(10)}
    elif stage in (1, 5):
        torso = Image.new('RGBA', (4, 8))
        for y, row in enumerate(('.KK.', 'KGGK', 'KGGK', '.SK.', '.SK.', 'DSSK', 'DGSK', '.DK.')):
            for x, c in enumerate(row):
                torso.putpixel((x, y), COLORS[c])
        result[0] = torso
        for target, reference in ((1, 3), (2, 2), (3, 5), (4, 4),
                                  (5, 7), (6, 6), (7, 9), (8, 8)):
            result[target] = piece(art, reference)
    elif stage == 4:
        result = {0: piece(art, 0), 1: piece(art, 1)}
        legs = Image.new('RGBA', (4, 8))
        for y, row in enumerate(('DGDK', 'DGGK', 'DGDK', 'D.DK', 'D.DK', 'K.KK', 'K.KK', 'K.KK')):
            for x, c in enumerate(row):
                legs.putpixel((x, y), COLORS[c])
        result[2] = legs
        for target, reference in ((3, 4), (4, 5), (5, 6), (6, 7), (7, 8), (8, 9)):
            result[target] = piece(art, reference)
    for index, image in result.items():
        pixels = []
        for p in image.getdata():
            if stage == 6 and role(p) == 'G':
                level = 85 if p[1] <= 85 else 170
                p = (level, level, level, p[3])
            pixels.append(native_color(p, palette))
        image.putdata(pixels)
    return result


def generate(directory, replace=False):
    directory = Path(directory)
    assert replace or not (directory / 'enemies.json').exists(), 'Existing edits protected; use another output directory or --replace'
    directory.mkdir(parents=True, exist_ok=True)
    game = json.loads((ROOT / 'build/port/assets.json').read_text())['game']
    base = (ROOT / 'build/port/BASE.DAT').read_bytes()
    _, rifleman = apply_rifleman(base, game)
    existing = {(r['stage'], r['form']): {p['index'] for p in r['pieces']} for r in rifleman['regions']}
    rom = (ROOT / 'assets/Operation Wolf (U) [!].sms').read_bytes()
    regions = []
    for stage in range(7):
        offset = game['stages'][stage]['offset']
        palette = base[offset + 35840:offset + 35856]
        ordinary = used(rom, stage, MILITARY[stage])
        vehicles = used(rom, stage, VEHICLES[stage])
        protected = used(rom, stage, PROTECTED[stage])
        source = Image.open(ROOT / f'assets/graphics/source/stage-{stage}-normal.png').convert('RGBA')
        canonical = {i: reduce_piece(piece(source, i, 2), palette, i in vehicles) for i in ordinary - protected}
        canonical.update(helicopter_pieces(source, palette, vehicles - protected))
        for index, image in soldier_pieces(stage, palette).items():
            if index in canonical:
                canonical[index] = image
        for form in FORMS:
            path = ROOT / f'assets/graphics/source/stage-{stage}-{form}.png'
            original = Image.open(path).convert('RGBA')
            selected = set(ordinary)
            protected_here = set(protected)
            if form == 'special' and stage in SPECIAL:
                prefix = 84 if stage == 1 else 80
                selected = {i for i in ordinary if i >= prefix} | used(rom, stage, SPECIAL[stage])
                # Civilian art is intentionally different during these phases.
                # Protect phase-specific civilians, not their unused normal CHR.
                phase_civilians = (9, 10) if stage == 1 else ()
                protected_here = used(rom, stage, phase_civilians)
            selected -= protected_here | existing.get((stage, form), set())
            image = Image.new('RGBA', (64, 64))
            entries = []
            for index in sorted(selected):
                high = piece(original, index, 2)
                normal_high = piece(source, index, 2)
                mirrored = form == 'flipped' and index < COUNTS[stage] * 2
                if form == 'special' and high.tobytes() != normal_high.tobytes():
                    replacement = reduce_piece(high, palette, stage == 5)
                else:
                    assert high.tobytes() == (ImageOps.mirror(normal_high) if mirrored else normal_high).tobytes(), ('Unexpected source form', stage, form, index)
                    replacement = canonical[index]
                    if mirrored:
                        replacement = ImageOps.mirror(replacement)
                image.paste(replacement, sprite_origin(index))
                entries.append({'index': index, 'mirrored': mirrored})
            name = f'stage-{stage}-{form}.png'
            image.save(directory / name)
            regions.append({'stage': stage, 'form': form, 'asset': name,
                            'source_sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
                            'pieces': entries, 'protected_indices': sorted(protected_here),
                            'actor_kinds': list(SPECIAL[stage] if form == 'special' and stage in SPECIAL else MILITARY[stage])})
    manifest = {'format': 'opwolf-enemy-redraw-1', 'size': [64, 64],
                'method': 'Native soldier adaptations and material-cluster retouch of remaining military sprites; original poses and palettes.',
                'source_rom_sha256': hashlib.sha256(rom).hexdigest(), 'regions': regions}
    (directory / 'enemies.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('Prepared', sum(len(r['pieces']) for r in regions), 'enemy pieces in', len(regions), 'editable atlases')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=ROOT / 'assets/graphics/redraw/enemies')
    parser.add_argument('--replace', action='store_true')
    args = parser.parse_args()
    generate(args.output, args.replace)
