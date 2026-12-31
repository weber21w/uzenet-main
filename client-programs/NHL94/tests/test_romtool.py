import argparse
import importlib.util
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("romtool", ROOT / "tools/romtool.py")
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)
parser = argparse.ArgumentParser()
parser.add_argument("--rom", type=Path, required=True)
parser.add_argument("--packrom", type=Path, required=True)
ARGS, remaining = parser.parse_known_args()


class RomToolTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw = tool.read_rom(ARGS.rom)
        cls.rom, cls.info = tool.normalize(cls.raw)
        cls.payload = tool.make_payload(cls.rom)

    def test_headered_and_unheadered_agree(self):
        self.assertEqual(tool.normalize(self.rom)[0], self.rom)
        self.assertEqual(self.info["checksum"], "0x9b52")
        self.assertEqual(self.info["reset_vector"], "0x801a")

    def test_corrupted_rom_rejected(self):
        corrupt = bytearray(self.rom)
        corrupt[100] ^= 1
        with self.assertRaises(ValueError):
            tool.normalize(corrupt)

    def test_same_checksum_different_revision_rejected(self):
        corrupt = bytearray(self.rom)
        corrupt[0], corrupt[1] = corrupt[1], corrupt[0]
        self.assertNotEqual(corrupt, self.rom)
        with self.assertRaisesRegex(ValueError, "reference revision"):
            tool.normalize(corrupt)

    def test_lorom_windows_and_mirrors(self):
        for bank in range(256):
            for low in (0x8000, 0x801A, 0xFFFF):
                address = bank << 16 | low
                if bank in (0x7E, 0x7F):
                    with self.assertRaises(ValueError):
                        tool.lorom_offset(address)
                else:
                    self.assertEqual(tool.lorom_offset(address),
                                     ((bank % 32) * 32768 + low - 32768))
        for address in (-1, 0x1000000, 0x7E8000, 0x000010, 0x7F9000):
            with self.assertRaises(ValueError):
                tool.lorom_offset(address)

    def test_payload_layout(self):
        self.assertEqual(len(self.payload), 1049088)
        self.assertEqual(self.payload[512:], self.rom)
        self.assertEqual(self.payload[:8], b"NH94DATA")
        self.assertEqual(struct.unpack_from("<HHII", self.payload, 8),
                         (1, 512, 1048576, 512))
        self.assertEqual(self.payload[60:512], bytes(452))

    def test_real_packrom_and_tamper_detection(self):
        with tempfile.TemporaryDirectory(prefix="nhl94-packaging-") as folder:
            folder = Path(folder)
            # Packaging-only AVR fixture: JMP 0. It is never a game release.
            (folder / "fixture.hex").write_text(":040000000C9400005C\n:00000001FF\n")
            (folder / "payload.bin").write_bytes(self.payload)
            subprocess.run([
                sys.executable, str(ROOT / "tools/romtool.py"), "pack",
                "--hex", str(folder / "fixture.hex"), "--payload", str(folder / "payload.bin"),
                "--packrom", str(ARGS.packrom.resolve()), "--output", str(folder / "fixture.uze"),
            ], check=True, capture_output=True)
            image = (folder / "fixture.uze").read_bytes()
            info = tool.verify_uze(image, self.payload)
            self.assertEqual(info["uze_bytes"], 1111040)
            self.assertEqual(info["dependency_offset"], 61952)
            for offset in (512 + 4, 0x195, 61952, len(image) - 1):
                corrupt = bytearray(image)
                corrupt[offset] ^= 1
                with self.assertRaises(ValueError):
                    tool.verify_uze(corrupt, self.payload)
            with self.assertRaises(ValueError):
                tool.verify_uze(image[:-1], self.payload)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0], *remaining])
