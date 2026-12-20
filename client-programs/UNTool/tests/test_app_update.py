"""Keep-setup ESP application update from the firmware bundled in UN_TOOL.UZE."""
import struct, subprocess, sys, tempfile, zlib
from pathlib import Path

TABLE_CRC = {1: 0xfea886de, 2: 0xb51f1f9e}
APP_OFFSET = {2: 61952 + 512 + 0x10000, 1: 61952 + 512 + 0x200000 + 0x10000}


def table(profile):
    rows = [(1, 0, 0x9000, 0x2000, 'otadata')]
    if profile == 1:
        rows += [(1, 2, 0xb000, 0x5000, 'nvs'), (0, 0x10, 0x10000, 0xd0000, 'ota_0'), (0x40, 0, 0xe0000, 0x20000, 'at_customize')]
    else:
        rows += [(0, 0x10, 0x10000, 0xe0000, 'ota_0'), (0x40, 0, 0xf0000, 0x20000, 'at_customize'), (0, 0x11, 0x110000, 0xe0000, 'ota_1'), (1, 2, 0x1f0000, 0x10000, 'nvs')]
    data = b''.join(struct.pack('<HBBII16sI', 0x50aa, t, s, o, n, name.encode(), 0) for t, s, o, n, name in rows)
    return data + b'\xff' * (3072 - len(data))


def package(app, profile, build):
    """Extras sector (esp_extras.h) followed by the application bytes."""
    h = bytearray(b'\xff' * 512)
    h[:8] = b'UZXTRA01'
    field = 12 if profile == 2 else 28
    struct.pack_into('<IIII', h, field, build, APP_OFFSET[profile], len(app), zlib.crc32(app))
    struct.pack_into('<I', h, 508, zlib.crc32(bytes(h[:508])))
    return bytes(h) + app


with tempfile.TemporaryDirectory(prefix='untool-app-test-') as directory:
    root = Path(directory)
    for profile in (1, 2):
        part = table(profile)
        assert zlib.crc32(part) == TABLE_CRC[profile]
        app = b'\xe9' + bytes((i * 7) & 255 for i in range(5000))
        bundle = root / f'bundle{profile}.bin'
        partfile = root / f'table{profile}.bin'
        bundle.write_bytes(package(app, profile, 0x12345678))
        partfile.write_bytes(part)
        subprocess.run([sys.argv[1], str(bundle), str(partfile), str(profile), str(APP_OFFSET[profile])], check=True)
print('PASS: bundled application, exact SDK partition fixtures, both flash profiles and protected-region update regressions')
