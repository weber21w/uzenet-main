"""Render original dialogue wording in native 160x118 pixels.

Use the repository's 6x8 bitmap font at 1:1, with proportional horizontal
spacing. Preserve original portraits/borders and the last line of dialogue
in each speaker's box. No font data or drawing code is added to the AVR.
"""
from pathlib import Path
from PIL import Image
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
FONT = ROOT.parents[1] / 'gfx/fonts/6x8/font-6x8-full.png'
TEXT_RECTS = ((56, 36, 251, 106), (6, 124, 201, 194))
BOXES = ((35, 20, 121, 35), (5, 67, 120, 35))


def glyphs():
    atlas = np.array(Image.open(FONT).convert('RGB'))
    result = {}
    for code in range(32, 125):
        tile = np.any(atlas[:, (code-32)*6:(code-31)*6] != 0, axis=2)
        cols = np.flatnonzero(tile.any(axis=0))
        result[chr(code)] = Image.fromarray((tile[:, cols[0]:cols[-1]+1] if len(cols) else tile[:, :2]).astype('uint8')*255)
    return result


GLYPHS = glyphs()


def width(text):
    return sum(GLYPHS[c].width+1 for c in text)-bool(text)


def lines(text, pixels):
    result = []
    line = ''
    for word in text.split():
        assert width(word) <= pixels, word
        candidate = (line+' '+word).lstrip()
        if width(candidate) > pixels:
            result.append(line)
            line = word
        else:
            line = candidate
    if line:
        result.append(line)
    assert ' '.join(result) == ' '.join(text.split())
    return result


def foreground(scene, index):
    original = Image.open(ROOT/scene['pages'][index]['art']).convert('RGBA')
    # Remove every old glyph (including its shadow) before scaling the art.
    for rect in TEXT_RECTS:
        original.paste((0, 0, 0, 0), rect)
    image = original.resize((160, 118), Image.Resampling.NEAREST)
    speakers = {}
    for page in scene['pages'][:index+1]:
        speakers[page['speaker'] == scene['player']] = page['text']
    layouts = []
    for player, text in speakers.items():
        x, y, w, h = BOXES[0 if player else 1]
        wrapped = lines(text, w-1)
        assert len(wrapped)*8+1 <= h, (scene['player'], index, text, wrapped)
        for row, line in enumerate(wrapped):
            cursor = x
            for char in line:
                mask = GLYPHS[char]
                image.paste((0, 0, 0, 255), (cursor+1, y+row*8+1), mask)
                image.paste((255, 255, 255, 255), (cursor, y+row*8), mask)
                cursor += mask.width+1
        layouts.append(dict(player=player, text=text, lines=wrapped, bounds=[x,y,w,h]))
    return image, layouts


def ending_foreground(scene, index):
    image = Image.open(ROOT/scene['pages'][index]['art']).convert('RGBA')
    image.paste(image.getpixel((24, 200)), (20, 148, 236, 203))
    image = image.resize((160, 118), Image.Resampling.NEAREST)
    text = scene['pages'][index]['text']
    wrapped = lines(text, 132)
    assert len(wrapped) <= 3, (scene['player'], index, wrapped)
    for row, line in enumerate(wrapped):
        x = 14
        for char in line:
            mask = GLYPHS[char]
            image.paste((0,0,0,255), (x+1, 80+row*8+1), mask)
            image.paste((255,255,255,255), (x, 80+row*8), mask)
            x += mask.width+1
    return image, [dict(text=text,lines=wrapped,bounds=[14,80,133,25])]
