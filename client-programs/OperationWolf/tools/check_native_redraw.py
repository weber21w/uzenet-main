"""Verify that native redraws replace only complete, mirrored source families."""
import hashlib
import json
from pathlib import Path
import shutil
import tempfile

from PIL import Image

from check import OUT, ROOT
from native_redraw import apply


def walking_pose_components(data, game):
    """Regression for the reported split walker, in valid source directions."""
    from graphics import atlas_image, sprite_origin
    from prepare_enemy_redraw import poses
    rom = (ROOT / 'assets/Operation Wolf (U) [!].sms').read_bytes()
    cases = []
    signed = lambda n: n - 256 if n >= 128 else n
    for stage in (1, 5):
        offset = game['stages'][stage]['offset']
        palette = data[offset + 35840:offset + 35856]
        for frame, form in ((0, 1), (1, 0), (2, 1), (3, 0), (4, 1), (5, 0)):
            at = offset + 35856 + form * 2048
            atlas = atlas_image(data[at:at + 2048], palette)
            image = Image.new('RGBA', (24, 24))
            for y, x, tile in reversed(poses(rom, stage, 0)[frame]):
                xx, yy = sprite_origin(tile // 2)
                image.alpha_composite(atlas.crop((xx, yy, xx + 4, yy + 8)),
                                      (signed(x) // 2 + 10, signed(y) // 2 + 2))
            points = {(x, y) for y in range(24) for x in range(24) if image.getpixel((x, y))[3]}
            components = []
            while points:
                pending, count = [points.pop()], 0
                while pending:
                    x, y = pending.pop()
                    count += 1
                    for p in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                        if p in points:
                            points.remove(p)
                            pending.append(p)
                components.append(count)
            assert len(components) == 1, ('Disconnected walking body', stage, frame, form, components)
            cases.append({'stage': stage, 'frame': frame, 'form': form, 'connected_body_pixels': components[0]})
    return cases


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
    original_detail = 0
    original_by_form = {}
    for region in manifest['regions']:
        original_by_form[region['stage'], region['form']] = set(region.get('original_detail_indices', []))
        at = game['stages'][region['stage']]['offset'] + 35856 + ('normal', 'flipped', 'special').index(region['form']) * 2048
        for index in region['protected_indices']:
            start = at + index * 16
            assert redraw[start:start + 16] == base[start:start + 16], ('Civilian/shared piece changed', region['stage'], region['form'], index)
            protected += 1
        for index in region.get('original_detail_indices', []):
            start = at + index * 16
            assert redraw[start:start + 16] == base[start:start + 16], ('Original vehicle/guard detail changed', region['stage'], region['form'], index)
            original_detail += 1
    walking = walking_pose_components(redraw, game)
    mirrored = 0
    for family in (r for r in record['regions'] if r['form'] == 'normal'):
        at = game['stages'][family['stage']]['offset'] + 35856
        for p in family['pieces']:
            piece = p['index'] * 16
            normal = redraw[at + piece:at + piece + 16]
            flipped = redraw[at + 2048 + piece:at + 2048 + piece + 16]
            for row in range(8):
                a, b = normal[row * 2:row * 2 + 2]
                if p['index'] in original_by_form.get((family['stage'], 'flipped'), set()):
                    # Original flipped CHR was reduced after source mirroring,
                    # so its 2:1 sample phase differs from mirroring 4 pixels.
                    start = at + 2048 + piece + row * 2
                    expected = base[start:start + 2]
                else:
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
              'enemy_atlases': len(record['enemy_assets']), 'verified_mirror_fixed_or_source_variant_pairs': mirrored,
              'protected_civilian_and_shared_pieces': protected, 'invalid_edits_rejected': rejected,
              'original_vehicle_and_guard_piece_instances': original_detail,
              'connected_walking_poses': walking,
              'primitive_pixels': [4, 8], 'bytes_changed': len(changed)}
    (OUT / 'native-redraw-checks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
