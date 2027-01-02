"""Editable native-resolution artwork; packing never changes game state."""
from functools import lru_cache
import hashlib
import json
from pathlib import Path

from PIL import Image
from extract_assets import OUT, dac_rgb, rgb332

STRIDE = 7680
NAMES = ('Communication Center', 'Jungle', 'Village', 'Ammunition Dump',
         'Prison Camp', 'Airport', 'Surprise Attack')
FORMS = ('normal', 'flipped', 'special')


def sprite_origin(sprite):
    """Group consecutive 16x16 source blocks into a readable 8x16 pose."""
    group, cell = divmod(sprite, 4)
    return group % 8 * 8 + cell % 2 * 4, group // 8 * 16 + cell // 2 * 8


def hud_origin(tile):
    if tile < 45:
        return tile % 17 * 8, tile // 17 * 8
    return (tile - 45) // 2 * 16, 24 + (tile - 45) % 2 * 8


def rgb(value):
    return tuple(round(c) for c in dac_rgb(value))


def active_card(number):
    assert 1 <= number <= 40
    offset = json.loads((OUT / 'assets.json').read_text())['game']['payload_bytes']
    data = (OUT / 'WOLF.DAT').read_bytes()
    return data[offset + (number - 1) * STRIDE:offset + number * STRIDE]


def unpack(data, palette, width, height):
    values = [v for b in data for v in (b >> 4, b & 15)]
    assert len(values) == width * height
    im = Image.new('RGBA', (width, height))
    im.putdata([(*rgb(palette[v]), 255) for v in values])
    return im


def atlas_image(data, palette):
    assert len(data) == 2048
    im = Image.new('RGBA', (64, 64))
    for sprite in range(128):
        xx, yy = sprite_origin(sprite)
        for y in range(8):
            for x in range(4):
                b = data[sprite * 16 + y * 2 + x // 2]
                v = (b >> (0 if x & 1 else 4)) & 15
                im.putpixel((xx + x, yy + y), (*rgb(palette[v]), 255 if v else 0))
    return im


@lru_cache(maxsize=256)
def color_map(palette, sprite):
    allowed = range(1, 16) if sprite else range(16)
    colors = [rgb(v) for v in palette]
    result = []
    for value in range(256):
        c = rgb(value)
        result.append(15 if sprite and value == 0 else min(allowed, key=lambda i:
            sum((a - b) ** 2 for a, b in zip(c, colors[i]))))
    return result


def indices(image, palette, sprite=False, reference=None, original_palette=None):
    mapping = color_map(tuple(palette), sprite)
    pixels = list(image.convert('RGBA').getdata())
    if reference is None:
        return [0 if sprite and a < 128 else mapping[rgb332((r, g, b))] for r, g, b, a in pixels]
    assert len(reference) == len(pixels)
    old_colors = [rgb(v) for v in original_palette]
    # Keep original indices for unchanged pixels, including duplicate blacks.
    # This also lets a swatch recolor an existing palette index globally.
    return [0 if sprite and p[3] < 128 else old if (not sprite or old) and p[:3] == old_colors[old]
            else mapping[rgb332(p[:3])] for p, old in zip(pixels, reference)]


def raw_indices(data):
    return [v for b in data for v in (b >> 4, b & 15)]


def atlas_values(data):
    result = [0] * 4096
    for sprite in range(128):
        xx, yy = sprite_origin(sprite)
        for y in range(8):
            at = (yy + y) * 64 + xx
            result[at:at + 4] = raw_indices(data[sprite * 16 + y * 2:sprite * 16 + y * 2 + 2])
    return result


def packed(values):
    assert len(values) % 2 == 0
    return bytes((a << 4) | b for a, b in zip(values[::2], values[1::2]))


def atlas_bytes(image, palette, reference=None, original_palette=None):
    pixels = indices(image, palette, True, atlas_values(reference) if reference is not None else None, original_palette)
    return b''.join(packed([pixels[(sprite_origin(sprite)[1] + y) * 64 + sprite_origin(sprite)[0] + x]
                           for x in range(4)]) for sprite in range(128) for y in range(8))


def intro_frames(scenes):
    frames = [bytes(scenes[:7168])]
    at = 40 * STRIDE
    while scenes[at] != 254:
        frame = bytearray(frames[max(0, len(frames) - 2)])
        while scenes[at] != 255:
            y, left, n = scenes[at:at + 3]
            assert 8 <= y < 80 and left + n <= 64 and n
            at += 3
            frame[y * 64 + left:y * 64 + left + n] = scenes[at:at + n]
            at += n
        frames.append(bytes(frame))
        at += 1
    assert len(frames) == 172
    return frames


def intro_stream(frames):
    stream = bytearray()
    max_bytes = max_rows = 0
    for i in range(1, len(frames)):
        previous, current = frames[max(0, i - 2)], frames[i]
        rows = changed = 0
        for y in range(8, 80):
            a, b = previous[y * 64:(y + 1) * 64], current[y * 64:(y + 1) * 64]
            differences = [x for x in range(64) if a[x] != b[x]]
            if differences:
                left, right = differences[0], differences[-1] + 1
                stream.extend((y, left, right - left))
                stream.extend(b[left:right])
                rows += 1
                changed += right - left
        stream.append(255)
        max_rows, max_bytes = max(max_rows, rows), max(max_bytes, changed)
    stream.append(254)
    assert len(stream) <= 0xa000, 'Edited intro exceeds the 40 KiB SPI animation region'
    return bytes(stream), max_rows, max_bytes


def write_stage_atlases(data, game, output=OUT):
    for stage in range(7):
        off = game['stages'][stage]['offset']
        atlas = data[off + 35856:off + 42000]
        assert len(atlas) == 6144
        (output / f'stage-{stage}-atlas.bin').write_bytes(atlas)
        if stage == 0:
            legacy = atlas[:2048] + atlas[2048:3232]
            (output / 'game_sprites.h').write_text('static const uint8_t game_sprites[] PROGMEM={' + ','.join(map(str, legacy)) + '};\n')


def apply(directory, base, scenes, game, output=OUT):
    directory = Path(directory)
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((directory / 'manifest.json').read_text())
    assert manifest['format'] == 'opwolf-editable-graphics-1'
    sheet = Image.open(directory / 'graphics.png').convert('RGBA')
    assert list(sheet.size) == manifest['size'], 'Do not resize the editable graphics sheet'
    groups, originals = {}, {}
    for group in manifest['palettes']:
        x, y, w, h = group['rect']
        assert (w, h) == (128, 8)
        values = []
        for i in range(16):
            block = sheet.crop((x + i * 8, y, x + i * 8 + 8, y + 8))
            assert block.getchannel('A').getextrema() == (255, 255), 'Palette swatches must be opaque'
            colors = {rgb332(p[:3]) for p in block.getdata()}
            assert len(colors) == 1, f"Repaint each complete palette swatch: {group['id']} index {i}"
            values.append(colors.pop())
        for slot, value in group['fixed'].items():
            assert values[int(slot)] == value, f"Reserved palette color changed: {group['id']} index {slot}"
        groups[group['id']] = values
        originals[group['id']] = group['values']
    data, cards = bytearray(base), bytearray(scenes[:40 * STRIDE])
    original_frames = intro_frames(scenes)
    frames = [None] * 172
    seen = set()
    for entry in manifest['entries']:
        key = entry['id']
        assert key not in seen, ('Duplicate graphics entry', key)
        seen.add(key)
        x, y, w, h = entry['rect']
        assert x >= 0 and y >= 0 and x + w <= sheet.width and y + h <= sheet.height, key
        im = sheet.crop((x, y, x + w, y + h))
        kind = entry['kind']
        palette = groups.get(entry.get('palette'))
        original_palette = originals.get(entry.get('palette'))
        if kind in ('world', 'sprites'):
            stage = entry['stage']
            assert 0 <= stage < 7
            assert entry['palette'] == f'stage-{stage}', key
            off = game['stages'][stage]['offset']
            data[off + 35840:off + 35856] = bytes(palette)
            if kind == 'world':
                assert (w, h) == (512, 72), key
                source_values = [v for row in range(8,80) for v in raw_indices(base[off+row*320:off+row*320+256])]
                pixel_values = indices(im, palette, reference=source_values, original_palette=original_palette)
                for row in range(72):
                    line = packed(pixel_values[row * 512:(row + 1) * 512])
                    at = off + (row + 8) * 320
                    data[at:at + 320] = line + line[:64]
            else:
                assert (w, h) == (64, 64) and entry['form'] in FORMS, key
                at = off + 35856 + FORMS.index(entry['form']) * 2048
                data[at:at + 2048] = atlas_bytes(im, palette,base[at:at+2048],original_palette)
        elif kind == 'title':
            assert (w, h) == (128, 84)
            data[:84 * 64] = packed(indices(im, palette,reference=raw_indices(base[:84*64]),original_palette=original_palette))
            data[7168:7184] = bytes(palette)
        elif kind == 'card':
            n = entry['card']
            assert 2 <= n <= 40 and (w, h) == (128, 84 if n >= 37 else 72), key
            at = (n - 1) * STRIDE + (0 if n >= 37 else 8 * 64)
            cards[at:at + h * 64] = packed(indices(im, palette,reference=raw_indices(scenes[at:at+h*64]),original_palette=original_palette))
            at = (n - 1) * STRIDE + 7168
            cards[at:at + 16] = bytes(palette)
        elif kind == 'intro':
            assert (w, h) == (128, 72) and 0 <= entry['frame'] < 172, key
            assert entry['palette'] == 'intro', key
            frames[entry['frame']] = bytes(8 * 64) + packed(indices(im, palette,
                reference=raw_indices(original_frames[entry['frame']][8*64:80*64]),original_palette=original_palette)) + bytes(32 * 64)
        elif kind == 'hud':
            assert (w, h) == (136, 40), key
            tiles = []
            for n in range(51):
                xx, yy = hud_origin(n)
                tile = im.crop((xx, yy, xx + 8, yy + 8))
                tiles.append(bytes(rgb332(p[:3]) for p in tile.getdata()))
            assert all(tiles[n][56:] == bytes(8) for n in (*range(37), 46, 48, 50)), 'Keep the skipped final HUD glyph/icon scanline black'
            import build_hud
            # Preserve the appended punctuation outside the original editable sheet.
            build_hud.emit(tiles+[build_hud.colon_tile()],output)
        else:
            raise AssertionError(('Unknown graphics kind', kind))
    required = {'title', 'hud'} | {f'intro-{i:03}' for i in range(172)} | {f'card-{i:02}' for i in range(2, 41)}
    required |= {f'stage-{s}-world' for s in range(7)} | {f'stage-{s}-{form}' for s in range(7) for form in FORMS}
    assert seen == required, ('Missing/extra editable artwork', sorted(required - seen), sorted(seen - required))
    assert all(f is not None and len(f) == 7168 for f in frames)
    palette = groups['intro']
    cards[:7168] = frames[0]
    cards[7168:7184] = bytes(palette)
    stream, max_rows, max_bytes = intro_stream(frames)
    cards.extend(stream)
    cards.extend(bytes((-len(cards)) % 512))
    write_stage_atlases(data, game, output)
    report = {'sheet_sha256': hashlib.sha256((directory / 'graphics.png').read_bytes()).hexdigest(),
              'entries': len(seen), 'intro_stream_bytes': len(stream),
              'intro_max_changed_rows': max_rows, 'intro_max_changed_bytes': max_bytes,
              'fixed_sprite_footprints': [4, 8], 'gameplay_state_changed': False,
              'palette_groups': len(groups)}
    (output / 'graphics-import.json').write_text(json.dumps(report, indent=2) + '\n')
    return bytes(data), bytes(cards), report
