"""Verify that native redraws replace only complete, mirrored source families."""
import hashlib
import json
from pathlib import Path
import shutil
import tempfile

from PIL import Image

from check import OUT, ROOT
from native_redraw import apply


def main():
    base = (OUT / 'BASE.DAT').read_bytes()
    game = json.loads((OUT / 'assets.json').read_text())['game']
    redraw, record = apply(base, game)
    repeated, again = apply(base, game)
    assert redraw == repeated and record == again, 'Non-deterministic redraw import'
    assert len(redraw) == len(base)
    build = json.loads((OUT / 'build.json').read_text())
    if not build['graphics_import']:
        assert (OUT / 'WOLF.DAT').read_bytes()[:len(base)] == redraw, 'Built payload does not match current native artwork'
    allowed = set()
    for region in record['regions']:
        stage, form = region['stage'], region['form']
        at = game['stages'][stage]['offset'] + 35856 + ('normal', 'flipped', 'special').index(form) * 2048
        if region.get('family') != 'remaining-enemies':
            assert sorted(p['reference'] for p in region['pieces']) == list(range(14))
        for p in region['pieces']:
            allowed.update(range(at + p['index'] * 16, at + p['index'] * 16 + 16))
    changed = {i for i, (a, b) in enumerate(zip(base, redraw)) if a != b}
    assert changed and changed <= allowed, 'Redraw changed unrelated art or game data'
    directory = ROOT / 'assets/graphics/redraw'
    manifest = json.loads((directory / 'enemies/enemies.json').read_text())
    protected = 0
    for region in manifest['regions']:
        at = game['stages'][region['stage']]['offset'] + 35856 + ('normal', 'flipped', 'special').index(region['form']) * 2048
        for index in region['protected_indices']:
            start = at + index * 16
            assert redraw[start:start + 16] == base[start:start + 16], ('Civilian/shared piece changed', region['stage'], region['form'], index)
            protected += 1
    mirrored = 0
    for family in (r for r in record['regions'] if r['form'] == 'normal'):
        at = game['stages'][family['stage']]['offset'] + 35856
        for p in family['pieces']:
            piece = p['index'] * 16
            normal = redraw[at + piece:at + piece + 16]
            flipped = redraw[at + 2048 + piece:at + 2048 + piece + 16]
            for row in range(8):
                a, b = normal[row * 2:row * 2 + 2]
                expected = bytes(((b & 15) << 4 | b >> 4, (a & 15) << 4 | a >> 4)) if p['index'] < (37,36,36,34,16,16,34)[family['stage']] * 2 else bytes((a,b))
                assert flipped[row * 2:row * 2 + 2] == expected, ('Mirrored limb', family['stage'], piece, row)
            mirrored += 1
    rejected = []
    with tempfile.TemporaryDirectory(prefix='opwolf-native-redraw-') as name:
        edited = Path(name) / 'redraw'
        shutil.copytree(directory, edited)
        region = manifest['regions'][0]
        path = edited / 'enemies' / region['asset']
        original = path.read_bytes()
        image = Image.open(path).convert('RGBA')
        image.crop((0, 0, 63, 64)).save(path)
        try:
            apply(base, game, edited)
        except AssertionError as error:
            assert '64x64' in str(error)
            rejected.append('resized enemy atlas')
        else:
            raise AssertionError('Resized enemy atlas was accepted')
        path.write_bytes(original)
        from graphics import sprite_origin
        image = Image.open(path).convert('RGBA')
        image.putpixel(sprite_origin(region['pieces'][0]['index']), (123, 45, 67, 255))
        image.save(path)
        try:
            apply(base, game, edited)
        except AssertionError as error:
            assert 'mission palette' in str(error)
            rejected.append('color outside mission palette')
        else:
            raise AssertionError('Unrepresentable enemy color was accepted')
    report = {'status': 'passed', 'uze_sha256': hashlib.sha256((OUT / 'OPWOLF.UZE').read_bytes()).hexdigest(),
              'scope': 'Native asset packing contract; no gameplay or timing claim',
              'deterministic': True, 'only_selected_sprite_bytes_changed': True,
              'built_native_payload_verified': not bool(build['graphics_import']),
              'palettes_backgrounds_scripts_and_descriptors_unchanged': True,
              'complete_rifleman_families': sum(r.get('family') != 'remaining-enemies' for r in record['regions']),
              'enemy_atlases': len(record['enemy_assets']), 'mirror_or_fixed_piece_pairs': mirrored,
              'protected_civilian_and_shared_pieces': protected, 'invalid_edits_rejected': rejected,
              'primitive_pixels': [4, 8], 'bytes_changed': len(changed)}
    (OUT / 'native-redraw-checks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
