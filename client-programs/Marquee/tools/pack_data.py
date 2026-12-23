#!/usr/bin/env python3
"""Packs everything the 644 ROM loads into the coprocessor into one file,
which packrom appends to MARQUEE.UZE (gameinfo dependency=).

MARQUEE.DAT, little-endian:
  header, 32 bytes:
    'MQDAT1\\0\\0'
    u16 records
    u16 pad_in, play_hud, frame_no      VM data offsets the ROM writes or reads
    u16 stack_top                       VM data size (VM_CONFIG stack_top)
    u8  code_slot, data_slot
    u16 weapon_bytes                    one weapon's frames (0: all resident)
    padding to 32
  records, each: u8 kind, u8 slot, u8 buf_type, u8 0, u32 length, bytes
    kind 1: ARENA_LOAD into slot
    kind 2: copy to the 644's SPI RAM at address 0 (the trimmed build's weapons)

usage: pack_data.py BUILD_DIR OUT
"""
import os
import struct
import sys

SLOT_VM_CODE, SLOT_VM_DATA = 14, 15
BUF_VM_CODE, BUF_VM_DATA = 0x08, 0x09


def map_lookup(path, name):
    data = False
    for line in open(path):
        if line.startswith('# data'):
            data = True
            continue
        if line.startswith('#'):
            data = False
            continue
        f = line.split()
        if data and len(f) >= 2 and f[1] == name:
            return int(f[0])
    raise SystemExit('pack_data: %s not in %s' % (name, path))


def main():
    b, out = sys.argv[1], sys.argv[2]
    code = open(os.path.join(b, 'marquee.code.bin'), 'rb').read()
    data = open(os.path.join(b, 'marquee.data.bin'), 'rb').read()
    mp = os.path.join(b, 'marquee.map')
    recs = [(1, SLOT_VM_CODE, BUF_VM_CODE, code), (1, SLOT_VM_DATA, BUF_VM_DATA, data)]
    a = open(os.path.join(b, 'assets.bin'), 'rb').read()
    p = 0
    while p < len(a):
        slot, typ, n = struct.unpack_from('<BBI', a, p)
        recs.append((1, slot, typ, a[p + 6:p + 6 + n]))
        p += 6 + n
    wpath = os.path.join(b, 'weapons.bin')
    wbytes = 0
    if os.path.exists(wpath):
        w = open(wpath, 'rb').read()
        recs.append((2, 0, 0, w))
        wbytes = len(w) // 7
    hdr = b'MQDAT1\0\0' + struct.pack('<HHHHHBBH', len(recs), map_lookup(mp, 'pad_in'),
                                      map_lookup(mp, 'play_hud'), map_lookup(mp, 'frame_no'),
                                      len(data), SLOT_VM_CODE, SLOT_VM_DATA, wbytes)
    hdr += b'\0' * (32 - len(hdr))
    with open(out, 'wb') as f:
        f.write(hdr)
        for kind, slot, typ, d in recs:
            f.write(struct.pack('<BBBBI', kind, slot, typ, 0, len(d)) + d)
    print('%s: %d records, %d bytes' % (out, len(recs), os.path.getsize(out)))


if __name__ == '__main__':
    main()
