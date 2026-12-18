"""Exhaust the packed-pair raster's palette and pointer constraints."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from tile_encoding import pair_tables


class TileEncodingTests(unittest.TestCase):
    def test_every_color_pair_has_safe_adjacent_lookup(self):
        encode, palette = pair_tables()
        self.assertEqual(len(palette), 256)
        self.assertEqual(len(set(encode.values())), 225)
        for left in range(15):
            for right in range(15):
                offset = encode[left | (right << 4)]
                # LD X+ must stay inside the aligned palette page. The
                # reserved guard uses $FE; no visible pair may consume it.
                self.assertLess(offset, 254)
                self.assertEqual(palette[offset:offset+2], bytes([left, right]))


if __name__ == "__main__":
    unittest.main()
