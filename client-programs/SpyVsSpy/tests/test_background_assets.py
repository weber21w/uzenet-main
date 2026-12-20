"""Check background constraints which affect native sprite priority."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from background_assets import compile_background
from tile_encoding import pair_tables


class BackgroundAssetsTests(unittest.TestCase):
    def test_equal_colors_keep_distinct_source_opacity(self):
        pixels = bytes(256*240)
        opaque = bytearray(256*240)
        for y in range(8):
            opaque[y*256+8:y*256+16] = bytes([3])*8
        files, metadata = compile_background(pixels, opaque, pair_tables()[0])
        self.assertEqual(metadata["background_patterns"], 2)
        clear, solid = files["vram.bin"][:2]
        self.assertNotEqual(clear, solid)
        self.assertEqual(files["opacity.bin"][clear*8:clear*8+8], bytes(8))
        self.assertEqual(files["opacity.bin"][solid*8:solid*8+8], bytes([255])*8)

    def test_unrepresentable_backgrounds_are_rejected(self):
        pixels = bytearray(256*240)
        pixels[0] = 15
        with self.assertRaisesRegex(ValueError, "scene colors"):
            compile_background(pixels, bytes(len(pixels)), pair_tables()[0])
        pixels[0] = 0
        # 184 distinct three-pixel patterns exceed 128 ROM + 55 drawable RAM.
        for index in range(184):
            start = (index//32)*8*256+(index % 32)*8
            pixels[start:start+3] = bytes([index % 15, index//15 % 15, index//225])
        with self.assertRaisesRegex(ValueError, "tile capacity"):
            compile_background(pixels, bytes(len(pixels)), pair_tables()[0])


if __name__ == "__main__":
    unittest.main()
