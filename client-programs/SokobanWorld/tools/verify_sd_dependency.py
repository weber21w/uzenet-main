#!/usr/bin/env python3
from pathlib import Path
import re
import struct

root = Path(__file__).resolve().parents[1]
src = (root / 'SOKOWRLD.c').read_text()
mk = (root / 'default' / 'Makefile').read_text()
info = (root / 'gameinfo.properties').read_text()
dat_path = root / 'default' / 'SOKOWRLD.DAT'

assert '#define SOKODATA_FILE_NAME       "SOKOWRLD.UZE"' in src
assert '#define SOKODATA_BASE_OFFSET     (512UL+61440UL)' in src
assert 'static FRESULT SokoDataSeek(uint32_t offset)' in src
assert 'SOKODATA_BASE_OFFSET + offset' in src
code = re.sub(r'/\*.*?\*/|//.*?$', '', src, flags=re.S | re.M)
assert re.search(r'pf_mount\s*\(\s*(?:0|NULL)\s*\)', code) is None
assert 'dependency=SOKOWRLD.DAT' in info
assert 'mouse=support' in info
assert re.search(r'^%\.uze:\s*\$\(TARGET\)\s+prepare-data\s*$', mk, re.M)
assert re.search(r'^\s*\$\(UZEBIN_DIR\)/packrom\s+\$\(GAME\)\.hex\s+\$@\s+\$\(INFO\)\s*$', mk, re.M)
assert '$(GAME).*' not in mk.split('clean:', 1)[1].split('## Other dependencies',1)[0]

if not dat_path.exists():
    raise AssertionError('default/SOKOWRLD.DAT is missing')
dat = dat_path.read_bytes()
assert len(dat) == 52224, f'unexpected SOKOWRLD.DAT size {len(dat)}'
assert dat[:8] == b'SOKOEDIT'
assert dat[8] == 6 and dat[12:16] == b'SW06'

# Synthetic packrom layout check: 512-byte UZE header + fixed 60 KiB program
# region + dependency.
base = 512 + 61440
image = bytearray(base + len(dat))
image[base:] = dat
assert image[base:base+16] == dat[:16]
custom_rel = 22528
assert custom_rel % 512 == 0
assert (base + custom_rel) % 512 == 0
music_rel = custom_rel + 13*512
assert int.from_bytes(dat[52:56], 'little') == music_rel and music_rel % 512 == 0
assert dat[music_rel:music_rel+4] == b'PCE5'
hdr = struct.unpack_from('<16H', dat, music_rel + 4)
songs_off, songs_len, blob_off, blob_len, waves_off, waves_len, vm_code_off, vm_code_len = hdr[:8]
assert blob_len == 9679 and waves_len == 288 and songs_len == 8360
assert vm_code_len > 8000 and music_rel + vm_code_off + vm_code_len <= len(dat)
coop_rel = music_rel + 42*512
assert int.from_bytes(dat[58:62], 'little') == coop_rel and coop_rel % 512 == 0
assert dat[62] == 12 and coop_rel + 12*128 == len(dat)

print('PASS embedded UZE dependency layout (v6 SW06 + PCE5 + 12 Co-op), PFF mount usage, and packaging rules')
