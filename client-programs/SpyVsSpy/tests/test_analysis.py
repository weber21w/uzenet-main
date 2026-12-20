"""Exercise analysis failure paths and control-flow boundaries, without ROM data."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from rom import Rom, chr_pixels
from disassemble import recover, reviewed_regions
from hashlib import sha256


class AnalysisTests(unittest.TestCase):
    def test_chr_bitplanes_and_pixel_order(self):
        tile = bytes([0x80, 0x40] + [0] * 6 + [0x40, 0x40] + [0] * 6)
        decoded = chr_pixels(tile)[0]
        self.assertEqual(decoded[:8], bytes([1, 2, 0, 0, 0, 0, 0, 0]))
        self.assertEqual(decoded[8:16], bytes([0, 3, 0, 0, 0, 0, 0, 0]))

    def test_branches_calls_and_unreachable_data(self):
        prg = bytearray(32768)
        # BNE $8004; RTS; data $AA; JSR $800A; RTS; data; data; RTS.
        prg[:11] = bytes([0xd0, 2, 0x60, 0xaa, 0x20, 0x0a, 0x80, 0x60, 0, 0, 0x60])
        code, owner, edges, unresolved = recover(prg, [0x8000])
        self.assertEqual(set(code), {0x8000, 0x8002, 0x8004, 0x8007, 0x800a})
        self.assertNotIn(0x8003, owner)
        self.assertFalse(unresolved)
        self.assertEqual(len(edges), 2)

    def test_overlapping_instruction_boundaries_fail(self):
        prg = bytearray(32768)
        prg[:4] = b"\xad\x60\x80\x60"
        with self.assertRaisesRegex(ValueError, "Conflicting"):
            recover(prg, [0x8000, 0x8001])

    def test_indirect_jump_is_reported(self):
        prg = bytearray(32768)
        prg[:3] = b"\x6c\x5e\x00"
        code, owner, edges, unresolved = recover(prg, [0x8000])
        self.assertEqual(unresolved[0]["pointer"], 0x5e)
        self.assertEqual(len(code), 1)

    def test_bad_roms_are_rejected(self):
        header = b"NES\x1a\x02\x01\x01" + bytes(9)
        valid = header + bytes(32768 + 8192)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "test.nes"
            for raw in (b"", b"BAD!" + valid[4:], valid[:-1], valid + b"x",
                        valid[:6] + b"\x05" + valid[7:], valid[:7] + b"\x08" + valid[8:]):
                path.write_bytes(raw)
                with self.assertRaises(ValueError):
                    Rom.read(path)
            path.write_bytes(valid)
            self.assertEqual(Rom.read(path).mirroring, "vertical")

    def test_reviewed_data_cannot_hide_code_or_overlaps(self):
        prg = bytes(32768)
        region = {"start": "8000", "end_exclusive": "8004", "name": "example", "evidence": "test fixture",
                  "sha256": sha256(bytes(4)).hexdigest()}
        for owner, occupied, regions in (({0x8001: 0x8000}, set(), [region]),
                                         ({}, {0x8000}, [region]), ({}, set(), [region, region]),
                                         ({}, set(), [dict(region, start="7FFF")]),
                                         ({}, set(), [dict(region, sha256="invalid")])):
            with self.assertRaises(ValueError):
                reviewed_regions(prg, owner, occupied, regions)


if __name__ == "__main__":
    unittest.main()
