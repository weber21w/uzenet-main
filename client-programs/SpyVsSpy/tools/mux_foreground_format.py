"""Compact FG snapshot oracle, retaining exact native direct-field identities.

The second pass produces BG with sprite rendering disabled. A full composed
cell in the snapshot overrides all eight BG pixels, including background seen
through sprite transparency. Only cells with a clear FG mask use second-pass BG.
"""
import struct
from direct_frame_format import HEADER,OFFSETS,PALETTES,MASKS,FOREGROUND,MAX_FOREGROUND,to_sparse

BASE = 0x15924
FG_OFFSETS = 64
FG_PALETTES = FG_OFFSETS+482
FG_MASKS = FG_PALETTES+60
FG_PIXELS = FG_MASKS+960
CAPACITY = FG_PIXELS+MAX_FOREGROUND


def from_direct(field):
    to_sparse(field)  # Validate the source archive, including each FG length.
    header = bytearray(field[HEADER:HEADER+64])
    header[:4] = b'MFGS'
    struct.pack_into('<H',header,12,FG_PIXELS)
    return bytes(header)+field[OFFSETS:PALETTES]+field[PALETTES:MASKS]+field[MASKS:FOREGROUND]+field[FOREGROUND:]


def to_sparse_rows(snapshot,background):
    assert snapshot[:5] == b'MFGS\1' and struct.unpack_from('<H',snapshot,8)[0] == 240
    assert struct.unpack_from('<H',snapshot,12)[0] == FG_PIXELS
    offsets = struct.unpack_from('<241H',snapshot,FG_OFFSETS)
    assert offsets[0] == 0 and offsets[-1] <= MAX_FOREGROUND and len(snapshot) == FG_PIXELS+offsets[-1]
    assert len(background) == 15360
    rows = []
    for y in range(240):
        mask_bytes = snapshot[FG_MASKS+y*4:FG_MASKS+y*4+4]
        mask = int.from_bytes(mask_bytes,'little')
        assert mask.bit_count() <= 16 and offsets[y+1]-offsets[y] == 4*mask.bit_count()
        at = FG_PIXELS+offsets[y]
        packet = bytearray(mask_bytes)
        for cell in range(32):
            if mask >> cell & 1:
                packet += snapshot[at:at+4]
                at += 4
            else:
                packet += background[y*64+cell*2:y*64+cell*2+2]
        rows.append(bytes(packet))
    return rows
