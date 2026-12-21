"""Regressions for MARIA raster addressing and multi-row frame packing."""
from pathlib import Path
import unittest

from rip_7800_gfx import (
    FrameSpec, RomImage, blank_sheet, decode_maria_vertical_frame,
    paste_frame_as_tiles,
)
from emit_uzebox_assets_from_png import FrameRef, PngImage, frame_pixel
from mode13_palette import rgb332_to_uzebox


class GraphicsRipperTests(unittest.TestCase):
    def test_physical_dac_channels(self):
        self.assertEqual([rgb332_to_uzebox(value) for value in (0xE0, 0x1C, 0x03, 0xFC)],
                         [0x07, 0x38, 0xC0, 0x3F])

    def test_zone_offset_and_holey_dma(self):
        memory = bytearray(32768)
        memory[0x2F08] = 0x6C  # First raster: pointer $A808 + zone offset 7.
        memory[0x2808] = 0xFF  # Last raster of that zone.
        memory[0x3208] = 0xFF  # Code in a 16-line DMA hole must stay invisible.
        rom = RomImage(Path('synthetic'), 32768, bytes(memory), 0, 32768, 0, 'raw')
        rows = decode_maria_vertical_frame(FrameSpec('bird', 8, 0xA8, 0xA1, 0x1F, 4, 'actors'), rom)
        self.assertEqual(rows[0], [5, 6, 7, 0])
        self.assertEqual(rows[7], [7, 7, 7, 7])
        legs = decode_maria_vertical_frame(FrameSpec('feet', 8, 0xAB, 0xA4, 0x1F, 4, 'actors'), rom)
        self.assertEqual(legs[:3], [[0] * 4] * 3)
        self.assertEqual(legs[3], [5, 6, 7, 0])

    def test_lower_frame_rows_survive_later_frames(self):
        sheet = blank_sheet()
        originals = []
        cursor = 0
        for index in range(20):
            pixels = [[1 + (index + x + y) % 250 for x in range(16)] for y in range(16)]
            start = cursor
            cursor = paste_frame_as_tiles(sheet, pixels, cursor)
            originals.append((FrameRef('test', str(index), start, 4, 2, 2, 16, 16), pixels))
        image = PngImage(128, 128, [pixel for row in sheet for pixel in row])
        for ref, pixels in originals:
            self.assertEqual([[frame_pixel(image, ref, x, y) for x in range(16)] for y in range(16)], pixels)


if __name__ == '__main__':
    unittest.main()
