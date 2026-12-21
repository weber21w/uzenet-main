"""DX status bar from its inventory tilemap and original equipment tiles."""
import sys
from export_ladx import SRC, pack4, dac, rgb_values
from room_assets import pixels

sys.path.insert(0, str(SRC.parent/'tools'))
from lib.background_coder import BackgroundCoder

COLORS = [dac(c) for c in rgb_values((SRC/'data/palettes/inventory.asm').read_text())[:12]]
# Keep text white/black at 0/1 and actor colors at 4..7 and 12..15.
PALETTE = [255, 0, COLORS[9], COLORS[10], 0, 0, 0, 0,
           COLORS[0], COLORS[5], COLORS[6], 255]
HEARTS = (0xA9, 0xCE, 0xCD)
DUNGEON_NAMES = ['TAIL CAVE','BOTTLE GROTTO','KEY CAVERN','ANGLERS TUNNEL','CATFISHS MAW','FACE SHRINE','EAGLES TOWER','TURTLE ROCK','WIND FISH EGG','COLOR DUNGEON']

def tile(rom, number, palette=1, rich=True):
    if number == 0x7f:
        return bytes([0x88 if rich else 0]*32)
    assert number >= 0x80
    address = 0x2c*0x4000+0x800+(number-0x80)*16
    indices = (8, 9, 10, 1) if palette == 1 else (8, 2, 3, 1)
    if not rich:
        indices = (0, 1, 1, 1) if palette == 1 else (0, 2, 3, 1)
    return pack4([indices[c] for c in pixels(rom[address:address+16])])

def background(rom, rich=True):
    folder = SRC/'data/backgrounds'
    tiles = BackgroundCoder.decode((folder/'inventory.tilemap.encoded').read_bytes(), 20)[:40]
    attrs = BackgroundCoder.decode((folder/'inventory.attrmap.encoded').read_bytes(), 20)[:40]
    tiles[13:16] = bytes([HEARTS[0]]*3)
    tiles[30:33] = bytes([0xb0]*3)
    return b''.join(tile(rom, n, a, rich) for n,a in zip(tiles,attrs))

# Append dedicated HUD glyphs after the 160 dialogue-font tiles.
GLYPHS = [(n, 2) for n in HEARTS] + [(n, 1) for n in range(0xb0,0xba)]
GLYPHS += [(n, 1) for n in (0x84,0x85,0x86,0x87,0xba,0xb1,0x7f)]
GLYPHS += [(0x8e,1)] # Magic powder bag, after the original HUD glyph indices.

def glyphs(rom):
    return b''.join(tile(rom,n,p) for n,p in GLYPHS)
