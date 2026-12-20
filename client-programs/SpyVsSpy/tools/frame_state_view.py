"""Canonical source RAM view for the native alternating OAM backing pages.

This reconstructs physical storage, not expected game output. Both published
and staged pages remain compared byte for byte with the original-ROM oracle.
"""


def logical_state(raw, symbols, read_internal):
    raw = bytearray(raw)
    if 'spy_oam_swap' not in symbols:
        return raw
    def byte(name):
        return read_internal(symbols[name] & 65535, 1)[0]
    swap = byte('spy_oam_swap')
    virtual = byte('spy_oam_stage_virtual')
    prefix = byte('spy_oam_stage_prefix')
    assert swap in (0, 1) and virtual in (0, 1) and prefix <= 64
    front = bytes(raw[(2 ^ swap)*256:(2 ^ swap)*256+256])
    back = bytearray(raw[(3 ^ swap)*256:(3 ^ swap)*256+256])
    if virtual:
        back[4*prefix:] = front[4*prefix:]
        back[4*prefix::4] = bytes([0xf0])*(64-prefix)
    raw[0x200:0x300] = front
    raw[0x300:0x400] = back
    return raw
