"""Check orientation addressing and the complete exported room pictures."""
import json
import random
import struct
import unittest
from PIL import Image
from export_ladx import OUT, rgb_dac
from spi_tiles import SpiTiles, pack_orientations


def pixel(data, base, x, y):
    return (data[base+y*2+x//4] >> (6-2*(x%4))) & 3


class SpiTilesTests(unittest.TestCase):
    def test_all_orientations(self):
        rng = random.Random(14)
        source = [rng.randrange(4) for _ in range(64)]
        data = pack_orientations(source)
        self.assertEqual(len(data), 64)
        for flip in range(4):
            expected = Image.new('L', (8,8))
            expected.putdata(source)
            if flip & 1:
                expected = expected.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            if flip & 2:
                expected = expected.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
            self.assertEqual([pixel(data, flip*16, x,y) for y in range(8) for x in range(8)],
                             list(expected.getdata()))
        bank = SpiTiles()
        self.assertEqual([bank.reference(source, f << 5) for f in range(4)], [0,16,32,48])
        self.assertEqual(len(bank.data()), 64)

    def test_exported_room_pixels(self):
        meta = json.loads((OUT/'spi-tiles.json').read_text())
        tiles = (OUT/'BG4DIR.BIN').read_bytes()
        maps = (OUT/'BG4MAP.BIN').read_bytes()
        attrs = (OUT/'BG4ATTR.BIN').read_bytes()
        packed = (OUT/'LADXBG.DAT').read_bytes()
        header = struct.unpack_from('<4sBBHHHHH', packed)
        self.assertEqual(header[:3], (b'BG41',1,len(meta['rooms'])))
        self.assertEqual(header[3:7], (len(tiles)//64,len(tiles),len(maps),len(attrs)))
        self.assertEqual(header[7],sum(packed[16:]) & 65535)
        self.assertEqual(packed[16:],tiles+maps+attrs+bytes(meta['palettes']))
        self.assertEqual(len(tiles), meta['unique_tiles']*64)
        self.assertEqual(len(maps), len(meta['rooms'])*720)
        self.assertEqual(len(attrs), len(meta['rooms'])*360)
        for room_index, room in enumerate(meta['rooms']):
            references = struct.unpack_from('<360H', maps, room_index*720)
            preview = Image.open(OUT/f'room_{room}.png').convert('RGB')
            # HUD is deliberately blank in the old renderer; compare room area.
            for y in range(16,144):
                for x in range(160):
                    cell = y//8*20+x//8
                    ref = references[cell]
                    self.assertEqual(ref % 16, 0)
                    self.assertLessEqual(ref+16, len(tiles))
                    color = pixel(tiles, ref, x%8, y%8)
                    palette = attrs[room_index*360+cell] & 7
                    actual = rgb_dac(meta['palettes'][palette*4+color])
                    self.assertEqual(actual, preview.getpixel((x*4,y*4)), (room,x,y))


if __name__ == '__main__':
    unittest.main()
