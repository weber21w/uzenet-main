"""Pack native military redraws without changing palettes or descriptors.

The shared rifleman is matched against its complete source family. Remaining
enemy atlases carry explicit masks and source hashes, including special CHR.
Civilian/shared protected pieces are never replaced by the new atlases.
"""
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageOps
from graphics import FORMS, atlas_bytes, rgb, sprite_origin
from extract_assets import ROOT


def piece(image, number, scale=1):
    x, y = sprite_origin(number)
    return image.crop((x * scale, y * scale, (x + 4) * scale, (y + 8) * scale))


def correspondence(reference, target):
    colors = {}
    for p, q in zip(reference.getdata(), target.getdata()):
        if bool(p[3]) != bool(q[3]):
            return None
        if p[3]:
            if p in colors and colors[p] != q:
                return None
            colors[p] = q
    return colors


def apply_rifleman(data, game, directory=None):
    directory = Path(directory or ROOT / 'assets/graphics/redraw')
    metadata = json.loads((directory / 'rifleman.json').read_text())
    assert metadata['format'] == 'opwolf-native-redraw-1'
    art = Image.open(directory / metadata['asset']).convert('RGBA')
    assert art.size == (32, 16), 'Keep the native rifleman sheet at 32x16'
    assert set(art.getchannel('A').getdata()) <= {0, 255}, 'Use hard pixel edges'
    source = ROOT / 'assets/graphics/source'
    reference = Image.open(source / 'stage-0-normal.png').convert('RGBA')
    patterns = [(n, flip, ImageOps.mirror(piece(reference, n, 2)) if flip
                 else piece(reference, n, 2)) for n in range(14) for flip in (False, True)]
    result = bytearray(data)
    regions = []
    for family in metadata['families']:
        stage = family['stage']
        offset = game['stages'][stage]['offset']
        palette = data[offset + 35840:offset + 35856]
        for form in FORMS:
            original = Image.open(source / f'stage-{stage}-{form}.png').convert('RGBA')
            matches, colors = [], {}
            for index in range(128):
                target = piece(original, index, 2)
                found = [(n, flip, mapping) for n, flip, pattern in patterns
                         if (mapping := correspondence(pattern, target)) is not None]
                assert len(found) <= 1, ('Ambiguous source piece', stage, form, index)
                if found:
                    n, flip, mapping = found[0]
                    for p, q in mapping.items():
                        assert p not in colors or colors[p] == q, ('Inconsistent uniform', stage, form)
                        colors[p] = q
                    matches.append((index, n, flip))
            expected = [] if stage == 1 and form == 'special' else family['normal_indices']
            assert sorted(index for index, _, _ in matches) == sorted(expected), ('Source family changed', stage, form)
            assert not matches or sorted(n for _, n, _ in matches) == list(range(14))
            # Yellow helmet accent is new; retain the reserved cursor yellow.
            colors.setdefault((255, 255, 0, 255), (255, 255, 0, 255))
            if not matches:
                continue
            # Semantic colors need deliberate reduction: ordinary nearest-RGB
            # quantization makes peach skin cursor-yellow in the first mission.
            # Only the explicit helmet accent may consume reserved yellow.
            reduced = {}
            for p, q in colors.items():
                candidates = list(range(3, 16))
                if p[:3] == (255, 255, 0):
                    candidates = [2]
                elif p[:3] == (255, 170, 85):
                    candidates = [i for i in candidates if rgb(palette[i])[0] > rgb(palette[i])[1]
                                  and rgb(palette[i])[0] > rgb(palette[i])[2]]
                    assert candidates, ('Missing skin color', stage)
                reduced[p] = (*rgb(palette[min(candidates, key=lambda i:
                    sum((a - b) ** 2 for a, b in zip(q[:3], rgb(palette[i]))))]), 255)
            atlas = Image.new('RGBA', (64, 64))
            for index, n, flip in matches:
                replacement = piece(art, n)
                replacement.putdata([reduced[p] if p[3] else (0, 0, 0, 0)
                                     for p in replacement.getdata()])
                if flip:
                    replacement = ImageOps.mirror(replacement)
                atlas.paste(replacement, sprite_origin(index))
            packed = atlas_bytes(atlas, palette)
            start = offset + 35856 + FORMS.index(form) * 2048
            for index, _, _ in matches:
                at = start + index * 16
                result[at:at + 16] = packed[index * 16:index * 16 + 16]
            regions.append({'stage': stage, 'form': form,
                            'pieces': [{'index': i, 'reference': n, 'mirrored': f} for i, n, f in matches]})
    return bytes(result), {
        'asset': 'assets/graphics/redraw/rifleman.png',
        'asset_sha256': hashlib.sha256((directory / metadata['asset']).read_bytes()).hexdigest(),
        'style_reference_sha256': hashlib.sha256((directory / 'style-reference.png').read_bytes()).hexdigest(),
        'primitive_pixels': [4, 8], 'runtime_bytes_added': 0,
        'sprite_descriptors_changed': False, 'regions': regions,
        'bytes_changed': sum(a != b for a, b in zip(data, result)),
    }


def apply(data, game, directory=None):
    directory = Path(directory or ROOT / 'assets/graphics/redraw')
    result, record = apply_rifleman(data, game, directory)
    enemy_dir = directory / 'enemies'
    manifest = json.loads((enemy_dir / 'enemies.json').read_text())
    assert manifest['format'] == 'opwolf-enemy-redraw-1' and manifest['size'] == [64, 64]
    result = bytearray(result)
    seen = {(r['stage'], r['form'], p['index']) for r in record['regions'] for p in r['pieces']}
    assets = {}
    for region in manifest['regions']:
        stage, form = region['stage'], region['form']
        assert 0 <= stage < 7 and form in FORMS
        source = ROOT / f'assets/graphics/source/stage-{stage}-{form}.png'
        assert hashlib.sha256(source.read_bytes()).hexdigest() == region['source_sha256'], ('Source enemy CHR changed', stage, form)
        path = enemy_dir / region['asset']
        image = Image.open(path).convert('RGBA')
        assert image.size == (64, 64), 'Keep enemy atlases at native 64x64'
        assert set(image.getchannel('A').getdata()) <= {0, 255}, 'Use hard pixel edges'
        at = game['stages'][stage]['offset']
        palette = data[at + 35840:at + 35856]
        packed = atlas_bytes(image, palette)
        allowed_colors = {(*rgb(v), 255) for v in palette}
        start = at + 35856 + FORMS.index(form) * 2048
        assert len({p['index'] for p in region['pieces']}) == len(region['pieces'])
        for p in region['pieces']:
            index = p['index']
            assert 0 <= index < 128 and index not in region['protected_indices']
            assert (stage, form, index) not in seen, ('Overlapping redraws', stage, form, index)
            seen.add((stage, form, index))
            assert all(not px[3] or px in allowed_colors for px in piece(image, index).getdata()), ('Paint with the mission palette', stage, form, index)
            off = start + index * 16
            result[off:off + 16] = packed[index * 16:index * 16 + 16]
        record['regions'].append({'stage': stage, 'form': form, 'family': 'remaining-enemies',
                                  'pieces': region['pieces']})
        assets[str(path.relative_to(ROOT) if path.is_relative_to(ROOT) else path)] = hashlib.sha256(path.read_bytes()).hexdigest()
    record.update(enemy_assets=assets, enemy_manifest_sha256=hashlib.sha256((enemy_dir / 'enemies.json').read_bytes()).hexdigest(),
                  bytes_changed=sum(a != b for a, b in zip(data, result)))
    return bytes(result), record
