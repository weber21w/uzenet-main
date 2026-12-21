"""Packed chunky 2bpp SPI tiles, four contiguous orientations per tile.

Each 64-byte record contains normal, X, Y, XY at offsets 0, 16, 32, 48.
Pixels within a byte run from bits 7:6 (leftmost) to 1:0 (rightmost).
"""
import struct

TILE_STRIDE = 64
ORIENTATION_STRIDE = 16


def pack_orientations(pixels):
    if len(pixels) != 64 or any(p not in range(4) for p in pixels):
        raise ValueError('Expected 64 two-bit pixels')
    result = bytearray()
    for flip in range(4):
        for y in range(8):
            row = [pixels[(7-y if flip & 2 else y)*8 +
                          (7-x if flip & 1 else x)] for x in range(8)]
            for x in (0, 4):
                result.append(sum(row[x+i] << (6-2*i) for i in range(4)))
    return bytes(result)


class SpiTiles:
    def __init__(self):
        self.tiles = []
        self.ids = {}

    def reference(self, pixels, gbc_attribute):
        key = bytes(pixels)
        if key not in self.ids:
            if len(self.tiles) >= 1024:
                raise ValueError('Four-orientation tile bank exceeds 64 KiB')
            packed = pack_orientations(pixels)
            self.ids[key] = len(self.tiles)
            self.tiles.append(packed)
        # GBC bits 5/6 map directly to orientation bits 0/1.
        flip = (gbc_attribute >> 5) & 3
        return self.ids[key]*TILE_STRIDE + flip*ORIENTATION_STRIDE

    def data(self):
        return b''.join(self.tiles)

    @staticmethod
    def map_data(references):
        return struct.pack('<' + 'H'*len(references), *references)
