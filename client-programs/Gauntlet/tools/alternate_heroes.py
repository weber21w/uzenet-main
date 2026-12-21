"""Hero-only visual trial: source frames and palette fitting, no gameplay edits.

The sheet has 24 body cells, eight projectiles and five death cells per hero.
Only the body cells are used in this trial. Source facing order starts at up
and goes counterclockwise; the game starts at down and goes counterclockwise.
The third source pose is provisionally mapped to the NES attack pose.
"""
from collections import Counter
from functools import lru_cache
from pathlib import Path
import re
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
NAMES = ('warrior', 'valkyrie', 'wizard', 'elf')
STARTS = (396, 433, 470, 507)
KEY = (255, 0, 255)

def dac(rgb):
    r, g, b = rgb
    return round(r * 7 / 255) | (round(g * 7 / 255) << 3) | (round(b * 3 / 255) << 6)

def rgb(value):
    return (round((value & 7) * 255 / 7), round(((value >> 3) & 7) * 255 / 7),
            round((value >> 6) * 255 / 3))

@lru_cache(maxsize=4)
def frames(hero):
    sheet = Image.open(ROOT / 'assets/alternate-graphics/source.png').convert('RGB')
    result = []
    for pose in range(3):
        for direction in range(8):
            row, col = divmod(STARTS[hero] + pose * 8 + ((direction + 4) & 7), 44)
            cell = sheet.crop((3 + col * 18, 5 + row * 18, 19 + col * 18, 21 + row * 18))
            result.append([None if pixel == KEY else dac(pixel) for pixel in cell.get_flattened_data()])
    return result

def nearest(color, pool, indices):
    def distance(i):
        other = pool[i]
        return ((color & 7) - (other & 7))**2 + (((color >> 3) & 7) - ((other >> 3) & 7))**2 + 4 * ((color >> 6) - (other >> 6))**2
    return min(indices, key=distance)

def fit(background, heroes):
    # Match the runtime's pinned floor/marker/projectile entries. All room
    # colors are reserved before adding artwork: no seams around RAM tiles.
    pool = [0] * 16
    used = {0, 5, 14, 15}
    pool[0], pool[5], pool[14], pool[15] = background[0], background[5], 31, 15
    def allocate(color, opaque=False):
        legal = range(int(opaque), 16)
        for i in legal:
            if i in used and pool[i] == color:
                return i
        for i in range(1, 16):
            if i not in used:
                used.add(i)
                pool[i] = color
                return i
        return nearest(color, pool, legal)
    bg = [allocate(c) for c in background]
    assert all(pool[i] == c for i, c in zip(bg, background)), 'Background palette would change'
    images = [frames(hero) for hero in heroes]
    counts = Counter(c for bank in images for frame in bank for c in frame if c is not None)
    mapping = {color: allocate(color, True) for color, _ in counts.most_common()}
    packed = []
    for bank in images:
        pixels = [0 if c is None else mapping[c] for frame in bank for c in frame]
        packed.append(bytes((pixels[i] << 4) | pixels[i + 1] for i in range(0, len(pixels), 2)))
    assert all(len(bank) == 3072 for bank in packed)
    codec = (ROOT / 'player_codec.h').read_text()
    def table(name):
        return list(map(int, re.search(name + r'\[\d+\].*?=\{([^}]+)', codec)[1].split(',')))
    encode, sequence = table('pair_encode'), table('pair_sequence')
    backgrounds = bytes(encode[(bg[p * 4 + (v >> 2)] << 4) | bg[p * 4 + (v & 3)]] for p in range(4) for v in range(16))
    lut = bytes(pool[i] for i in sequence)
    report = dict(heroes=[NAMES[h] for h in heroes], opaque_colors=len(counts),
                  exact_colors=sum(pool[i] == color for color, i in mapping.items()),
                  changed_pixels=sum(counts[c] for c, i in mapping.items() if pool[i] != c),
                  opaque_pixels=sum(counts.values()), background_exact=True,
                  mappings={str(c): pool[i] for c, i in mapping.items()},
                  frame_bank_bytes=3072, extra_frame_bytes=0)
    return pool, backgrounds, lut, packed, report
