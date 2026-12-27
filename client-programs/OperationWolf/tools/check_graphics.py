"""Verify exact export/import and the editable artwork's packing contracts."""
import hashlib
import json
import shutil
import tempfile
from pathlib import Path

from PIL import Image
from extract_assets import ROOT, OUT
from graphics import apply


def main():
    directory = ROOT / 'assets/graphics'
    game = json.loads((OUT / 'assets.json').read_text())['game']
    base_path = OUT / 'BASE.DAT'
    base = base_path.read_bytes() if base_path.exists() else (OUT / 'WOLF.DAT').read_bytes()[:game['payload_bytes']]
    scenes = (ROOT / 'assets/presentation/scenes.bin').read_bytes()
    hud = (OUT / 'hud_tiles.bin').read_bytes()
    with tempfile.TemporaryDirectory(prefix='opwolf-graphics-') as name:
        temp = Path(name)
        editable = temp / 'sheet'
        editable.mkdir()
        shutil.copy2(directory / 'manifest.json', editable / 'manifest.json')
        shutil.copy2(directory / 'baseline.png', editable / 'graphics.png')
        b, s, _ = apply(editable, base, scenes, game, temp / 'baseline-output')
        assert b == base, 'Baseline sheet changed packed world/sprite/title data'
        assert s == scenes, 'Baseline sheet changed packed scenes or intro deltas'
        assert (temp / 'baseline-output/hud_tiles.bin').read_bytes() == hud
        image = Image.open(directory / 'baseline.png').convert('RGBA')
        palette = json.loads((directory / 'manifest.json').read_text())['palettes'][0]
        x, y, _, _ = palette['rect']
        from graphics import rgb
        recolor = palette['values'][3] ^ 255
        image.paste((*rgb(recolor), 255), (x + 24, y, x + 32, y + 8))
        image.save(editable / 'graphics.png')
        recolored, same_scenes, _ = apply(editable, base, scenes, game, temp / 'recolored-output')
        expected = bytearray(base)
        expected[game['stages'][0]['offset'] + 35840 + 3] = recolor
        assert recolored == expected and same_scenes == scenes, 'Palette-only edit changed pixel indices'
        changed_base, changed_scenes, imported = apply(directory, base, scenes, game, temp / 'edited-output')
        again_base, again_scenes, _ = apply(directory, base, scenes, game, temp / 'repeat-output')
        assert changed_base == again_base and changed_scenes == again_scenes, 'Import is not deterministic'
        assert len(changed_base) == len(base)
        for card in range(40):
            assert changed_scenes[card * 7680 + 7184:(card + 1) * 7680] == scenes[card * 7680 + 7184:(card + 1) * 7680], 'Changed presentation commands or HUD map'
        rejected = []
        image = Image.open(directory / 'baseline.png').convert('RGBA')
        image.crop((0, 0, image.width - 1, image.height)).save(editable / 'graphics.png')
        try:
            apply(editable, base, scenes, game, temp / 'invalid-size')
        except AssertionError as error:
            assert 'resize' in str(error)
            rejected.append('resized sheet')
        else:
            raise AssertionError('Resized sheet was accepted')
        palette = json.loads((directory / 'manifest.json').read_text())['palettes'][0]
        x, y, _, _ = palette['rect']
        image.paste((0, 0, 0, 255), (x + 8, y, x + 16, y + 8))
        image.save(editable / 'graphics.png')
        try:
            apply(editable, base, scenes, game, temp / 'invalid-palette')
        except AssertionError as error:
            assert 'Reserved palette' in str(error)
            rejected.append('changed cursor palette color')
        else:
            raise AssertionError('Changed reserved palette color was accepted')
    report = {'status': 'passed', 'baseline_roundtrip_byte_identical': True,
              'intro_delta_roundtrip_byte_identical': True, 'HUD_roundtrip_byte_identical': True,
              'deterministic_import': True, 'presentation_commands_unchanged': True,
              'palette_only_recolor_preserves_pixel_indices': True,
              'rejected_invalid_edits': rejected, 'import': imported,
              'base_bytes_changed': sum(a != b for a, b in zip(base, changed_base)),
              'scene_bytes_changed': sum(a != b for a, b in zip(scenes, changed_scenes)),
              'sheet_sha256': hashlib.sha256((directory / 'graphics.png').read_bytes()).hexdigest()}
    (OUT / 'graphics-checks.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
