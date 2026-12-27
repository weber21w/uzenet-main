"""Create one editable sheet of every stored, visible game bitmap.

Original references and the shipped sheet are retained separately. Regeneration
never overwrites an existing edited graphics.png without --replace.
"""
import argparse
from collections import deque
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter
from extract_assets import ROOT, OUT
from graphics import FORMS, NAMES, STRIDE, atlas_image, hud_origin, indices, intro_frames, rgb, sprite_origin, unpack

CARD_NAMES = (['intro'] + [f'map-{n}' for n in range(6)] + [f'brief-{n}' for n in range(6)] +
              ['clear'] + [f'portrait-{n}' for n in range(6)] +
              ['ending-0', 'ending-1', 'ending-2', 'ending-4', 'tally', 'death', 'empty', 'no-rescue',
               'supplies', 'continue', 'statistics', 'game-over', 'network-wait', 'network-error',
               'ambush', 'options'] + [f'attract-{n}' for n in range(4)])


def reduce_art(im, size):
    result = im.convert('RGB').resize(size, Image.Resampling.LANCZOS)
    return result.filter(ImageFilter.UnsharpMask(radius=.55, percent=90, threshold=3)).convert('RGBA')


def reduce_sprites(im):
    result = Image.new('RGBA', (64, 64))
    for n in range(64):
        x, y = sprite_origin(n * 2)
        cell = im.crop((x * 2, y * 2, x * 2 + 16, y * 2 + 16))
        cell = cell.resize((8, 8), Image.Resampling.LANCZOS)
        color = ImageEnhance.Contrast(cell.convert('RGB')).enhance(1.1).convert('RGBA')
        color.putalpha(cell.getchannel('A').point(lambda v: 255 if v >= 96 else 0))
        result.paste(color, (x, y))
    return result


def normalize(im, palette, sprite=False):
    values = indices(im, palette, sprite)
    result = Image.new('RGBA', im.size)
    result.putdata([(*rgb(palette[v]), 0 if sprite and v == 0 else 255) for v in values])
    return result


def ending_art(original):
    original = original.convert('RGB').copy()
    white = {(x, y) for y in range(192) for x in range(256) if original.getpixel((x, y)) == (255, 255, 255)}
    largest = []
    while white:
        seed = white.pop()
        queue, component = deque([seed]), [seed]
        while queue:
            x, y = queue.popleft()
            for p in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                if p in white:
                    white.remove(p)
                    queue.append(p)
                    component.append(p)
        if len(component) > len(largest):
            largest = component
    assert len(largest) > 500
    xs, ys = zip(*largest)
    ImageDraw.Draw(original).rectangle((min(xs), min(ys), max(xs), max(ys)), fill=original.getpixel((0, 0)))
    return reduce_art(original, (128, 72))


class Book:
    def __init__(self):
        self.image = Image.new('RGBA', (1024, 4096), (24, 28, 34, 255))
        self.draw = ImageDraw.Draw(self.image)
        self.entries, self.palettes = [], []

    def label(self, position, text):
        self.draw.text(position, text, fill=(220, 225, 230))

    def item(self, key, kind, im, x, y, **metadata):
        self.image.paste(im, (x, y))
        self.entries.append({'id': key, 'kind': kind, 'rect': [x, y, *im.size], **metadata})

    def palette(self, key, values, x, y, fixed):
        for i, value in enumerate(values):
            self.draw.rectangle((x + i * 8, y, x + i * 8 + 7, y + 7), fill=(*rgb(value), 255))
        self.palettes.append({'id': key, 'values': list(values), 'rect': [x, y, 128, 8], 'fixed': fixed})


def export(directory, replace=False):
    directory = Path(directory)
    assert not (directory / 'graphics.png').exists() or replace, 'Existing edits protected; choose another directory or --replace'
    directory.mkdir(parents=True, exist_ok=True)
    source = directory / 'source'
    source.mkdir(exist_ok=True)
    meta = json.loads((OUT / 'assets.json').read_text())['game']
    payload = (OUT / 'WOLF.DAT').read_bytes()
    scenes = (ROOT / 'assets/presentation/scenes.bin').read_bytes()
    from build_game import extract_stage
    for stage in range(7):
        if not all((source / f'stage-{stage}-{name}.png').exists() for name in ('world', *FORMS)):
            extract_stage(stage, source)
            print('Captured full-resolution artwork:', NAMES[stage], flush=True)
    books = [Book(), Book()]
    for book in books:
        book.label((8, 5), 'OPERATION WOLF / EDIT AT NATIVE PIXEL SIZE / PALETTE SWATCHES ARE 8x8 / SEE README')
    y = 28
    for stage in range(7):
        off = meta['stages'][stage]['offset']
        palette = list(payload[off + 35840:off + 35856])
        native = unpack(b''.join(payload[off + row * 320:off + row * 320 + 256] for row in range(8, 80)), palette, 512, 72)
        original = Image.open(source / f'stage-{stage}-world.png').convert('RGB')
        # Horizontal wrapping keeps the 1024-source-pixel panorama seam clean.
        extended = Image.new('RGB', (1032, 144))
        extended.paste(original.crop((1020, 0, 1024, 144)), (0, 0))
        extended.paste(original, (4, 0))
        extended.paste(original.crop((0, 0, 4, 144)), (1028, 0))
        filtered = reduce_art(extended, (516, 72)).crop((2, 0, 514, 72))
        # A pure low-pass reduction can erase the SMS's two-pixel textures
        # once mapped back to its small palette. Retain their point detail
        # while using the reconstructed image to soften jagged structure.
        point = original.resize((512, 72), Image.Resampling.NEAREST).convert('RGBA')
        clean = normalize(Image.blend(filtered, point, .6), palette)
        for book, world in zip(books, (native, clean)):
            book.label((8, y), f'{stage}: {NAMES[stage]} / 512x72 scrolling background')
            book.item(f'stage-{stage}-world', 'world', world, 8, y + 16, palette=f'stage-{stage}', stage=stage)
            book.label((816, y + 2), 'palette 0..F / 0,1,2,F locked')
            book.palette(f'stage-{stage}', palette, 816, y + 18, {'0': 0, '1': 255, '2': 63, '15': 0})
        for variant, form in enumerate(FORMS):
            native = atlas_image(payload[off + 35856 + variant * 2048:off + 35856 + (variant + 1) * 2048], palette)
            clean = normalize(reduce_sprites(Image.open(source / f'stage-{stage}-{form}.png').convert('RGBA')), palette, True)
            for book, im in zip(books, (native, clean)):
                book.label((552 + variant * 80, y), form.upper())
                book.item(f'stage-{stage}-{form}', 'sprites', im, 552 + variant * 80, y + 16,
                          palette=f'stage-{stage}', stage=stage, form=form)
        y += 104
    palette = list(payload[7168:7184])
    title = unpack(payload[:84 * 64], palette, 128, 84)
    improved = title.copy()
    original = Image.open(OUT / 'title-source.png').convert('RGB')
    original.save(source / 'title.png')
    improved.paste(reduce_art(original.crop((48, 16, 208, 56)), (96, 24)), (16, 8))
    improved.paste(reduce_art(original.crop((96, 136, 160, 162)), (40, 8)), (44, 60))
    improved = normalize(improved, palette)
    tiles = (OUT / 'hud_tiles.bin').read_bytes()
    hud = Image.new('RGBA', (136, 40), (0, 0, 0, 255))
    for n in range(51):
        im = Image.new('RGBA', (8, 8))
        im.putdata([(*rgb(v), 255) for v in tiles[n * 64:(n + 1) * 64]])
        hud.paste(im, hud_origin(n))
    for book, im in zip(books, (title, improved)):
        book.label((8, y), 'TITLE / native lettering retained')
        book.item('title', 'title', im, 8, y + 14, palette='title')
        book.palette('title', palette, 8, y + 100, {'0': 0})
        book.label((168, y), 'HUD: 51 actual 8x8 tiles, 17 per row')
        book.item('hud', 'hud', hud, 168, y + 14)
        book.label((328, y + 14), 'Sprites: 8x4 pose groups; four 4x8 cells per group.')
        book.label((328, y + 30), 'Transparent pixels are empty. Opaque black is palette F.')
        book.label((328, y + 46), 'Edit this sheet; do not resize or move the rectangles.')
        book.label((328, y + 62), 'Source/ contains the original-resolution references.')
    y += 124
    ref = ROOT / 'assets/presentation/reference'
    from build_presentation import POST, hud_lines
    for number in range(2, 41):
        cell = number - 2
        x, top = 8 + cell % 7 * 144, y + cell // 7 * 120
        block = scenes[(number - 1) * STRIDE:number * STRIDE]
        palette = list(block[7168:7184])
        height, row = (84, 0) if number >= 37 else (72, 8)
        native = unpack(block[row * 64:(row + height) * 64], palette, 128, height)
        clean = native.copy()
        if 2 <= number <= 7:
            original = Image.open(ref / f'brief{number - 2}.png').convert('RGB')
            for thumb in range(6):
                col, rr = thumb % 3, thumb // 3
                xx, yy = (24, 104, 184)[col], (26, 116)[rr]
                clean.paste(reduce_art(original.crop((xx, yy, xx + 48, yy + 40)), (36, 25)), (col * 43 + 3, rr * 36 + 9))
        elif 15 <= number <= 20:
            stage = number - 15
            h = 60 if len(hud_lines(POST[stage])) > 3 else 72
            clean.paste(reduce_art(Image.open(ref / f'post{stage}.png').crop((0, 0, 256, 144)), (128, h)), (0, 0))
        elif 21 <= number <= 24:
            clean = ending_art(Image.open(ref / f'end{(0, 1, 2, 4)[number - 21]}.png'))
        elif number in (26, 27):
            original = ROOT / 'build/death/reference' / ('death-120.png' if number == 26 else 'empty-120.png')
            if original.exists():
                image = Image.open(original).crop((0, 0, 256, 152))
                image.save(source / f'card-{number:02}.png')
                clean = reduce_art(image, (128, 72))
        elif number >= 37:
            clean = reduce_art(Image.open(ref / f'attract/panel-{number - 37}.png'), (128, 84))
        clean = normalize(clean, palette)
        for book, im in zip(books, (native, clean)):
            book.label((x, top), f'{number:02}: {CARD_NAMES[number - 1]}')
            book.item(f'card-{number:02}', 'card', im, x, top + 12, palette=f'card-{number:02}', card=number)
            book.palette(f'card-{number:02}', palette, x, top + 100, {'0': 0})
    y += 6 * 120
    frames = intro_frames(scenes)
    palette = list(scenes[7168:7184])
    for book in books:
        book.label((8, y), 'INTRO ANIMATION: 172 pictures at 30 Hz / shared palette / first frame is card 01')
        book.palette('intro', palette, 816, y, {'0': 0})
    y += 20
    # Keep the existing qualified intro initially. Every frame is editable;
    # compilation rebuilds its two-buffer deltas and checks the SPI limit.
    for i, frame in enumerate(frames):
        x, top = 8 + i % 7 * 144, y + i // 7 * 88
        im = unpack(frame[8 * 64:80 * 64], palette, 128, 72)
        for book in books:
            book.label((x, top), f'intro {i:03} / tick {i * 2}')
            book.item(f'intro-{i:03}', 'intro', im, x, top + 12, palette='intro', frame=i)
    height = y + 25 * 88
    for book, name in zip(books, ('baseline.png', 'graphics.png')):
        book.image.crop((0, 0, 1024, height)).save(directory / name)
    manifest = {'format': 'opwolf-editable-graphics-1', 'size': [1024, height],
                'entries': books[1].entries, 'palettes': books[1].palettes,
                'reference_uze_sha256': hashlib.sha256((ROOT / 'default/OPWOLF.UZE').read_bytes()).hexdigest(),
                'native_sprite_cell': [4, 8], 'source_sprite_cell': [8, 16],
                'sprite_layout': '8x4 pose groups, each 2x2 source cells in row-major order',
                'source_reference_directory': 'source',
                'initial_cleanup': 'Texture-preserving Lanczos/point blend for backgrounds; Lanczos and mild sharpening for illustrations; per-cell premultiplied-alpha sprite reduction; quantized to existing shared palettes; native text/HUD/intro retained'}
    (directory / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    comparison(directory, manifest)
    print(json.dumps({'editable_sheet': str(directory / 'graphics.png'), 'size': manifest['size'],
                      'editable_regions': len(manifest['entries']), 'palette_groups': len(manifest['palettes'])}, indent=2))


def comparison(directory, manifest):
    images = [Image.open(directory / name).convert('RGBA') for name in ('baseline.png', 'graphics.png')]
    entries = {e['id']: e for e in manifest['entries']}
    canvas = Image.new('RGB', (1040, 1120), '#181c22')
    draw = ImageDraw.Draw(canvas)
    for column, image in enumerate(images):
        xx = column * 520 + 8
        draw.text((xx, 8), 'SHIPPED / POINT SAMPLED' if column == 0 else 'INITIAL CLEANUP / EDITABLE', fill='white')
        y = 30
        for key, crop, scale in (('stage-0-world', (0, 0, 128, 72), 4),
                                 ('stage-0-normal', (0, 0, 64, 32), 8),
                                 ('card-15', (0, 0, 128, 72), 4)):
            x, top, w, h = entries[key]['rect']
            region = image.crop((x, top, x + w, top + h)).crop(crop)
            background = Image.new('RGBA', region.size, '#404850')
            background.alpha_composite(region)
            preview = background.convert('RGB').resize((region.width * scale, region.height * scale), Image.Resampling.NEAREST)
            draw.text((xx, y), key, fill='white')
            canvas.paste(preview, (xx, y + 16))
            y += preview.height + 36
    canvas.save(directory / 'comparison.png')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--output', type=Path, default=ROOT / 'assets/graphics')
    parser.add_argument('--replace', action='store_true')
    args = parser.parse_args()
    export(args.output, args.replace)
