"""Verify the cartridge built by the latest-ROM workflow before publication."""
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
build = ROOT / 'default/native'
image = (ROOT / 'default/JOUST78.UZE').read_bytes()
assert image[:6] == b'UZEBOX'
program_size = struct.unpack_from('<I', image, 8)[0]
assert 0 < program_size <= 61440
assert zlib.crc32(image[512:512 + program_size]) == struct.unpack_from('<I', image, 0x14e)[0]
payload = (build / 'JOUST-DATA.bin').read_bytes()
assert struct.unpack_from('<I', image, 0x195)[0] == len(payload)
assert len(image) == 61952 + len(payload)
assert image[61952:] == payload
assert all(value == 255 for value in image[512 + program_size:61952])
assert 'dependency=' in (build / 'gameinfo.properties').read_text()
assert 'RAM tiles: 62 x 32 = 1984 bytes' in (build / 'sram_budget.txt').read_text()
assert 'Required stack reserve: 176 bytes' in (build / 'sram_budget.txt').read_text()
# The normal entry point enforces assembly-only inputs. The linker enforces
# the flash boundary, fixed video addresses and stack reserve.
assert 'ltrans' not in (build / 'JOUST78.map').read_text()
print(f'Checked padded UZE: {program_size} program bytes, {len(payload)} embedded data bytes')
