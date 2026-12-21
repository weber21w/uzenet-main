"""Independent, hand-encoded examples of the retail image compression formats."""
import struct
import unittest
from psx_assets import decompress, Fighter


def image(kind, payload, padding=0):
    return struct.pack('<I', (padding << 30) | (kind << 24) | (len(payload)+4))+payload


class CompressionTests(unittest.TestCase):
    def test_raw(self):
        self.assertEqual(decompress(image(0, b'\x01\x02\x03\x04'), 0), b'\x01\x02\x03\x04')

    def test_sony_words(self):
        stream = struct.pack('<HH', 0x0201, 0x8000 | (7 << 9) | 4)
        self.assertEqual(decompress(image(1, stream), 0), bytes([1, 2, 7, 7, 7, 7]))

    def test_byte_rle(self):
        # Two literal bytes, then three repetitions of index 9.
        self.assertEqual(decompress(image(2, bytes([1, 3, 4, 254, 9])), 0), bytes([3, 4, 9, 9, 9]))

    def test_six_bit_rle(self):
        # Six-bit tokens: repeat index 9 three times, then literal 3 and 4.
        tokens = [2, 9, 33, 3, 4, 0, 0, 0]
        payload = bytearray()
        for i in range(0, len(tokens), 4):
            a, b, c, d = tokens[i:i+4]
            payload.extend(((a << 2) | (b >> 4), ((b & 15) << 4) | (c >> 2), ((c & 3) << 6) | d))
        self.assertEqual(decompress(image(3, payload, padding=3), 0), bytes([9, 9, 9, 3, 4]))

    def test_truncated_packet(self):
        with self.assertRaises(ValueError):
            decompress(image(2, bytes([3, 1])), 0)

    def test_expansion_limit(self):
        with self.assertRaises(ValueError):
            decompress(image(2, bytes([128, 1])), 0, limit=32)

    def test_extent_outside_file(self):
        with self.assertRaises(ValueError):
            decompress(struct.pack('<I', 100), 0)

    def test_animation_packed_xy(self):
        fighter = object.__new__(Fighter)
        fighter.data = struct.pack('<5I', 4, 4, 0x00010002, 16, 0)
        self.assertEqual(fighter.animation(0), [16])

    def test_palette_command_keeps_following_frame(self):
        fighter = object.__new__(Fighter)
        fighter.data = struct.pack('<4I', 4, 13, 24, 0)
        self.assertEqual(fighter.animation(0), [24])

    def test_slave_images_hold_actor_without_replacing_it(self):
        fighter = object.__new__(Fighter)
        fighter.data = struct.pack('<9I', 4, 100, 11, 120, 14, 124, 104, 0, 0)
        self.assertEqual(fighter.animation(0), [100, 100, 104])
        self.assertEqual(fighter.animation(0, channel='slave'), [120, 124])

    def test_select_second_script_part(self):
        fighter = object.__new__(Fighter)
        fighter.data = struct.pack('<5I', 4, 100, 0, 104, 0)
        self.assertEqual(fighter.animation(0, part=1), [104])

    def test_projectile_palette_can_have_twenty_four_colors(self):
        fighter = object.__new__(Fighter)
        fighter.load_address = 0x80010000
        fighter.palette = (0,)*64
        fighter.data = struct.pack('<I', 32)+bytes(40)+struct.pack('<I', 0x80010000)
        executable = bytearray(4096)
        struct.pack_into('<I24H', executable, 2048, 24, *range(24))
        fighter.executable = executable
        self.assertEqual(fighter.frame_palette(0), tuple(range(24)))


if __name__ == '__main__':
    unittest.main()
