"""Verify the padded single-UZE package and the recorded qualified release hash."""
import argparse
import hashlib
import json
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rom', type=Path, default=ROOT/'build/MarbleMadness.uze')
    args = parser.parse_args()
    expected = json.loads((ROOT/'release/manifest.json').read_text())
    raw = args.rom.read_bytes()
    assert len(raw) == expected['bytes'] and raw[:6] == b'UZEBOX', 'UZE identity/size'
    size = struct.unpack_from('<I', raw, 8)[0]
    offset = expected['payload_offset']
    assert size == expected['program_bytes'] and size <= 61440, 'Program size'
    assert zlib.crc32(raw[512:512+size]) == struct.unpack_from('<I', raw, 0x14e)[0], 'Program CRC'
    assert raw[512+size:offset] == b'\xff'*(offset-512-size), 'Application padding'
    assert struct.unpack_from('<I', raw, 0x195)[0] == expected['payload_bytes'], 'Dependency length'
    assert raw[offset:] == (ROOT/'assets/MMASSETS.DAT').read_bytes(), 'Embedded asset payload'
    assert len(raw[offset:]) == expected['payload_bytes'], 'Payload size'
    digest = hashlib.sha256(raw).hexdigest()
    assert digest == expected['sha256'], 'ROM differs from the qualified release; requalify changes before replacing release metadata'
    print('PASS single padded UZE:', args.rom, digest)


if __name__ == '__main__':
    main()
