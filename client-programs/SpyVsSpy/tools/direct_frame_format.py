"""Lossless external direct-field layout and strict host reference conversion.

This defines transport, not generated art or a resident foreground cache.
"""
import struct
from sparse_format import pair_tables,unpack

BASE = 0x18000
BG_BYTES = 15360
HEADER = BG_BYTES
OFFSETS = HEADER+64
PALETTES = OFFSETS+482
MASKS = PALETTES+60
FOREGROUND = MASKS+960
MAX_FOREGROUND = 8192
CAPACITY = FOREGROUND+MAX_FOREGROUND


def from_sparse(raw):
    assert raw[:5] == b'SPRS\1' and struct.unpack_from('<H',raw,8)[0] == 240
    offsets = struct.unpack_from('<241H',raw,64)
    assert offsets[0] == 0 and offsets[-1]+606 == len(raw)
    assert all(a <= b for a,b in zip(offsets,offsets[1:]))
    bg,fg,masks = bytearray(BG_BYTES),bytearray(),bytearray()
    starts = [0]
    for y in range(240):
        row = raw[606+offsets[y]:606+offsets[y+1]]
        mask = int.from_bytes(row[:4],'little')
        assert mask.bit_count() <= 16 and len(row) == 68+mask.bit_count()*2
        masks += row[:4]
        at = 4
        for x in range(32):
            if mask >> x & 1:
                fg += row[at:at+4]
                at += 4
            else:
                bg[y*64+x*2:y*64+x*2+2] = row[at:at+2]
                at += 2
        starts.append(len(fg))
    assert len(fg) <= MAX_FOREGROUND
    header = bytearray(64)
    header[:7] = b'SDIR\1'+raw[5:7]
    struct.pack_into('<HHH',header,8,240,len(fg),FOREGROUND)
    header[16:48] = raw[16:48]
    return bytes(bg+header+struct.pack('<241H',*starts)+raw[546:606]+masks+fg)


def to_sparse(data):
    header = data[HEADER:HEADER+64]
    assert header[:5] == b'SDIR\1' and struct.unpack_from('<H',header,8)[0] == 240
    assert struct.unpack_from('<H',header,12)[0] == FOREGROUND
    count = struct.unpack_from('<H',header,10)[0]
    assert count <= MAX_FOREGROUND and len(data) == FOREGROUND+count
    starts = struct.unpack_from('<241H',data,OFFSETS)
    assert starts[0] == 0 and starts[-1] == count
    payload,offsets = bytearray(),[0]
    for y in range(240):
        mask_bytes = data[MASKS+y*4:MASKS+y*4+4]
        mask = int.from_bytes(mask_bytes,'little')
        assert mask.bit_count() <= 16
        assert starts[y+1]-starts[y] == 4*mask.bit_count()
        at = FOREGROUND+starts[y]
        payload += mask_bytes
        for x in range(32):
            bg = data[y*64+x*2:y*64+x*2+2]
            if mask >> x & 1:
                assert bg == bytes(2)
                payload += data[at:at+4]
                at += 4
            else:
                payload += bg
        offsets.append(len(payload))
    sparse = bytearray(64)
    sparse[:7] = b'SPRS\1'+header[5:7]
    struct.pack_into('<HHHH',sparse,8,240,len(payload),64,606)
    sparse[16:48] = header[16:48]
    return bytes(sparse+struct.pack('<241H',*offsets)+data[PALETTES:PALETTES+60]+payload)


def tile_inventory(raw):
    """Measure full composed 8x8 tiles, also including BG pixels in mixed tiles.

    A tile is resident if any of its eight cell rows needs foreground. This
    conservative representation permits one tile index per 8x8 position.
    Results describe this corpus only, not all legal source states.
    """
    encode,_ = pair_tables()
    offsets = struct.unpack_from('<241H',raw,64)
    rows = [raw[606+offsets[y]:606+offsets[y+1]] for y in range(240)]
    pixels = [unpack(row) for row in rows]
    masks = [int.from_bytes(row[:4],'little') for row in rows]
    unique,bands,active = set(),[],0
    for by in range(30):
        band = set()
        for x in range(32):
            if not any(masks[by*8+j] >> x & 1 for j in range(8)):
                continue
            tile = bytes(encode[p[i]|p[i+1] << 4] for j in range(8)
                for p in [pixels[by*8+j][x*8:x*8+8]] for i in range(0,8,2))
            unique.add(tile)
            band.add(tile)
            active += 1
        bands.append(len(band))
    return dict(distinct_composed_tiles=len(unique),full_field_tile_bytes=len(unique)*32,
        maximum_distinct_tiles_in_eight_rows=max(bands),distinct_tiles_per_band=bands,
        active_tile_positions=active)
