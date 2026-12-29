#!/usr/bin/env python3
"""Build the UN_TOOL bundle extras block (layout in esp_extras.h).

It lives in the firmware slot's spare space after the bundled helpers, so the
UN_TOOL.UZE size and the network self-update are unchanged. It carries:
  * the bundled UzeNet application builds/sizes/CRCs (keep-setup update and the
    "older UzeNet firmware" check), plus earlier released build IDs;
  * Espressif's ESP8266 RAM flasher stub (Save/Restore ESP flash);
  * Espressif's last NonOS AT release (Restore Espressif FW): boot, the
    1024+1024 user1 image, init data, and a byte patch giving the 512+512 image.
"""
from __future__ import annotations
import hashlib, json, re, struct, zlib
from pathlib import Path

DEP_HEADER = 512
UZE_BASE = 61952                       # UN_TOOL.UZE offset of the dependency
OFFSET = DEP_HEADER + 3 * 1024 * 1024 + 589824  # dependency-relative
LIMIT = DEP_HEADER + 4 * 1024 * 1024 - 8192     # embedded CA starts here
TAG = b'UZXTRA01'
# Second sector, first in the payload (header + 512): MD5s for verifying an
# install or app update with the flasher stub's SPI_FLASH_MD5.
DIGEST_TAG = b'UZXTRA02'
TAG_SLOT = 496                          # dependency header: tag, offset, size
OLD_MAX, OLD2_MAX, PATCH_MAX = 22, 108, 69
STUB_TAG = re.compile(r'#define ESP_STUB_(TEXT_START|DATA_START|ENTRY) 0x([0-9a-f]+)UL')


def crc(data: bytes) -> int:
    return zlib.crc32(data) & 0xffffffff


def app_bytes(image: bytes) -> int:
    """ESP8266 RTOS SDK app: 8-byte header, segments, checksum padding, SHA-256."""
    if not image or image[0] != 0xe9:
        raise ValueError('application image header missing')
    off = 8
    for _ in range(image[1]):
        _, length = struct.unpack_from('<II', image, off)
        off += 8 + length
        if off > len(image):
            raise ValueError('application segment overruns slot')
    return ((off + 16) & ~15) + 32


def build_id(app: bytes) -> int:
    """UN_BUILD_ID follows the runtime-trace constants "STK1", [stack_bytes], dram_ptr.

    On ESP8266 Xtensa, 0x800/0xC00 stack sizes sit in the literal pool between
    "STK1" and the DRAM pointer (+12), whereas 0x1000 (4096 B) is synthesized
    via movi+slli so the DRAM pointer (0x3ffe0000..0x40000000) immediately
    follows "STK1" and UN_BUILD_ID sits at +8.
    """
    hits = []
    for stack_bytes in (0x800, 0xc00, 0x1000):
        marker = struct.pack('<II', 0x314b5453, stack_bytes)
        hits.extend((i, 12) for i in range(len(app) - 15) if app.startswith(marker, i))
    if not hits:
        magic = struct.pack('<I', 0x314b5453)
        pos = 0
        while True:
            pos = app.find(magic, pos)
            if pos < 0 or pos + 12 > len(app):
                break
            nxt = struct.unpack_from('<I', app, pos + 4)[0]
            if 0x3ffe0000 <= nxt < 0x40000000:
                hits.append((pos, 8))
            pos += 4
    if len(hits) != 1:
        raise ValueError(f'expected one build ID marker, found {len(hits)}')
    value = struct.unpack_from('<I', app, hits[0][0] + hits[0][1])[0]
    if value in (0, 0xffffffff):
        raise ValueError('invalid build ID')
    return value


def stub(header: Path):
    text = header.read_text()
    values = {k: int(v, 16) for k, v in STUB_TAG.findall(text)}
    out = {}
    for name in ('text', 'data'):
        body = text.split(f'esp_stub_{name}[] PROGMEM={{', 1)[1].split('};', 1)[0]
        out[name] = bytes(int(x) for x in body.replace('\n', '').split(',') if x.strip())
    if set(values) != {'TEXT_START', 'DATA_START', 'ENTRY'} or not out['text'] or not out['data']:
        raise ValueError('invalid generated stub header')
    return out['text'], values['TEXT_START'], out['data'], values['DATA_START'], values['ENTRY']


def stock(directory: Path):
    meta = json.loads((directory / 'PROVENANCE.json').read_text())
    files = {}
    for name, digest in meta['files'].items():
        data = (directory / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f'{name} does not match PROVENANCE.json')
        files[name] = data
    big, small = files['user1.2048.new.5.bin'], files['user1.1024.new.2.bin']
    if len(big) != len(small):
        raise ValueError('stock user1 images differ in size')
    patches = [(i, small[i]) for i in range(len(big)) if big[i] != small[i]]
    if len(patches) > PATCH_MAX or any(i >= 1 << 24 for i, _ in patches):
        raise ValueError('stock 1 MiB patch does not fit the extras header')
    return meta['version'], files['boot_v1.7.bin'], big, files['esp_init_data_default_v08.bin'], patches, small


def history(path: Path):
    ids = []
    for line in path.read_text().splitlines():
        line = line.split('#', 1)[0].strip()
        if line:
            ids.append(int(line.split()[0], 16))
    return ids


def digests(dep: bytes, apps, older2=()) -> bytes:
    """UZXTRA02: MD5 of the 2/4 MiB install image (the bytes Install writes),
    of the 1 MiB image (0xFF when absent), then of each bundled app, followed
    by optional overflow firmware history build IDs beyond OLD_MAX (22)."""
    d = bytearray(b'\xff' * 512)
    d[:8] = DIGEST_TAG
    size = struct.unpack_from('<I', dep, 16)[0]
    d[8:24] = hashlib.md5(dep[DEP_HEADER:DEP_HEADER + size]).digest()
    if dep[208:216] == b'UZFW1M01':
        at, n = struct.unpack_from('<II', dep, 216)
        d[24:40] = hashlib.md5(dep[at:at + n]).digest()
    for i, (_build, offset, n, _crc) in enumerate(apps):
        if n:
            d[40 + 16 * i:56 + 16 * i] = hashlib.md5(dep[offset - UZE_BASE:offset - UZE_BASE + n]).digest()
    if older2:
        d[72] = len(older2)
        for n, value in enumerate(older2):
            struct.pack_into('<I', d, 76 + 4 * n, value)
    struct.pack_into('<I', d, 508, crc(bytes(d[:508])))
    return bytes(d)


def build(dep: bytes, stub_header: Path, stock_dir: Path, history_file: Path) -> bytes:
    """Returns the extras block (header + payload), for dependency offset OFFSET."""
    h = bytearray(b'\xff' * 512)
    h[:8] = TAG
    apps = []
    for slot in (DEP_HEADER, DEP_HEADER + 0x200000):
        app_off = slot + 0x10000
        if slot != DEP_HEADER and dep[208:216] != b'UZFW1M01':
            apps.append((0xffffffff, 0, 0, 0)); continue
        size = app_bytes(dep[app_off:app_off + 0xe0000])
        app = dep[app_off:app_off + size]
        apps.append((build_id(app), UZE_BASE + app_off, size, crc(app)))
    current = {a[0] for a in apps}
    struct.pack_into('<IIII', h, 12, apps[0][0], apps[0][1], apps[0][2], apps[0][3])
    struct.pack_into('<IIII', h, 28, apps[1][0], apps[1][1], apps[1][2], apps[1][3])
    older = [i for i in dict.fromkeys(history(history_file)) if i not in current]
    if len(older) > OLD_MAX + OLD2_MAX:
        raise ValueError('too many firmware history entries')
    older1, older2 = older[:OLD_MAX], older[OLD_MAX:]
    h[44] = len(older1)
    for n, value in enumerate(older1):
        struct.pack_into('<I', h, 48 + 4 * n, value)
    version, boot, user1, init, patches, small = stock(stock_dir)
    name = version.encode('ascii')
    if len(name) > 15:
        raise ValueError('stock version name too long')
    h[136:152] = name.ljust(16, b'\0')
    text, text_addr, data, data_addr, entry = stub(stub_header)
    payload = bytearray()
    payload.extend(digests(dep, apps, older2))

    def place(blob: bytes) -> int:
        while len(payload) % 16:
            payload.append(0xff)
        at = UZE_BASE + OFFSET + 512 + len(payload)
        payload.extend(blob)
        return at
    struct.pack_into('<IIII', h, 152, place(text), len(text), crc(text), text_addr)
    struct.pack_into('<IIII', h, 168, place(data), len(data), crc(data), data_addr)
    struct.pack_into('<I', h, 184, entry)
    struct.pack_into('<III', h, 188, place(boot), len(boot), crc(boot))
    struct.pack_into('<III', h, 200, place(user1), len(user1), crc(user1))
    struct.pack_into('<III', h, 212, place(init), len(init), crc(init))
    patched = bytearray(user1)
    for i, value in patches:
        patched[i] = value
    if bytes(patched) != small:
        raise ValueError('stock patch does not reproduce the 512+512 image')
    struct.pack_into('<IH', h, 224, crc(small), len(patches))
    for n, (i, value) in enumerate(patches):
        struct.pack_into('<I', h, 232 + 4 * n, i | value << 24)
    total = 512 + len(payload)
    struct.pack_into('<I', h, 8, total)
    struct.pack_into('<I', h, 508, crc(bytes(h[:508])))
    block = bytes(h) + bytes(payload)
    if OFFSET + len(block) > LIMIT:
        raise ValueError('extras do not fit before the embedded CA')
    return block


def place_in(dep: bytearray, block: bytes):
    if any(b != 0xff for b in dep[OFFSET:LIMIT]):
        raise ValueError('extras area is not blank')
    dep[OFFSET:OFFSET + len(block)] = block
    dep[TAG_SLOT:TAG_SLOT + 8] = TAG
    struct.pack_into('<II', dep, TAG_SLOT + 8, OFFSET, len(block))


def validate(data: bytes, end: int) -> int:
    """For build_firmware_dependency.validate: checks the region, returns its start."""
    offset, size = struct.unpack_from('<II', data, TAG_SLOT + 8)
    if offset != OFFSET or not 512 < size or offset + size > end:
        raise SystemExit('ERROR: invalid extras geometry')
    h = data[offset:offset + 512]
    if h[:8] != TAG or crc(h[:508]) != struct.unpack_from('<I', h, 508)[0] or struct.unpack_from('<I', h, 8)[0] != size:
        raise SystemExit('ERROR: extras header damaged')
    if any(b != 0xff for b in data[offset + size:end]):
        raise SystemExit('ERROR: extras padding is not FF')
    for field in (152, 168, 188, 200, 212):
        at, n, c = struct.unpack_from('<III', h, field)
        rel = at - UZE_BASE
        if not offset + 512 <= rel or rel + n > offset + size or crc(data[rel:rel + n]) != c:
            raise SystemExit('ERROR: extras payload checksum mismatch')
    return offset
