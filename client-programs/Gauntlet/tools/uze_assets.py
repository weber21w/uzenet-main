"""Sector-aligned, read-only Gauntlet asset trailer (GAF2).

The firmware CRC/size cover only AVR program bytes. The standard UZE data
length at 405 describes the trailer after the padded 60 KiB program area.
Each 32-byte record holds a 13-byte NUL-terminated filename, three pad bytes,
size and absolute sector, then eight reserved bytes. assets.def fixes indices.
"""
import struct,re
from pathlib import Path

FIRST_SECTOR = 121
_catalog=re.findall(r'GAUNTLET_ASSET\(\w+,(\d+),"([^"]+)"\)',
                    (Path(__file__).resolve().parents[1]/'assets.def').read_text())
assert [int(i) for i,_ in _catalog]==list(range(1,len(_catalog)+1)) and len(_catalog)==11
ASSETS=tuple(name for _,name in _catalog)


def trailer(folder,saves=None):
    folder = Path(folder)
    directory = bytearray(((len(ASSETS) + 2 + 15) // 16) * 512)
    directory[:4] = b'GAF2'
    payload = bytearray()
    for i, name in enumerate(ASSETS, 1):
        data = (saves if saves is not None else bytes([255])*3072) if name=='SAVES.DAT' else (folder / name).read_bytes()
        record = i * 32
        encoded = name.encode('ascii')
        assert len(encoded) < 13
        directory[record:record + len(encoded)] = encoded
        sector = FIRST_SECTOR + (len(directory) + len(payload)) // 512
        struct.pack_into('<II', directory, record + 16, len(data), sector)
        payload += data + bytes((-len(data)) % 512)
    assert FIRST_SECTOR+(len(directory)+len(payload))//512<=65535,'BL5 catalog exceeds 32 MiB'
    return directory + payload


def verify(image, folder):
    """Validate firmware CRC plus every catalog range and source asset."""
    import zlib
    size = struct.unpack_from('<I', image, 8)[0]
    assert image[:8] == b'UZEBOX\x01\x00' and 0 < size <= 61440
    assert zlib.crc32(image[512:512 + size]) == struct.unpack_from('<I', image, 334)[0]
    assert len(image) == FIRST_SECTOR * 512 + struct.unpack_from('<I', image, 405)[0]
    assert image[FIRST_SECTOR * 512:FIRST_SECTOR * 512 + 4] == b'GAF2'
    end = FIRST_SECTOR * 512 + ((len(ASSETS) + 2 + 15) // 16) * 512
    for i, name in enumerate(ASSETS, 1):
        record = FIRST_SECTOR * 512 + i * 32
        assert image[record:record + 13].split(b'\0')[0].decode('ascii') == name
        count, sector = struct.unpack_from('<II', image, record + 16)
        data = image[sector*512:sector*512+count] if name=='SAVES.DAT' else (Path(folder) / name).read_bytes()
        if name=='SAVES.DAT':assert count==3072
        assert sector * 512 == end and count == len(data)
        assert image[end:end + count] == data, name
        end += (count + 511) // 512 * 512
    assert end == len(image)
    return dict(assets=len(ASSETS), bytes=len(image), pause_bytes=(Path(folder) / 'PAUSE.DAT').stat().st_size)


def find(image, name):
    """Return (record byte offset, payload byte offset, size) for test fixtures."""
    for record in range(FIRST_SECTOR * 512 + 32, len(image), 32):
        current = image[record:record + 13].split(b'\0')[0]
        if not current:raise KeyError(name)
        if current == name.encode('ascii'):
            size, sector = struct.unpack_from('<II', image, record + 16)
            return record, sector * 512, size
    raise KeyError(name)
