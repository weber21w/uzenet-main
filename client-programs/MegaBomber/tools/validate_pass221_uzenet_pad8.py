#!/usr/bin/env python3
"""Validate the pass221 8-bit controller contract through current descendants."""
from pathlib import Path
r=Path(__file__).resolve().parents[1]
u=(r/'uzenet.h').read_text(); i=(r/'input.h').read_text()
assert 'UzeNetPackPad' in u and 'UzeNetUnpackPad' in u
assert ('u8 uzenet_frame_pad[4];' in u) or ('u8 uzenet_frame_pad[2];' in u)
assert 'UN_CMD_PAD_DATA' in u
BTN_B=0x001; BTN_START=0x008; BTN_UP=0x010; BTN_DOWN=0x020
BTN_LEFT=0x040; BTN_RIGHT=0x080; BTN_A=0x100; BTN_X=0x200
MASK=BTN_B|BTN_START|BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_A|BTN_X
def pack(p): return (p & 0xf9) | ((p>>7)&0x06)
def unpack(p): return (p&0xf9) | ((p&0x06)<<7)
for p in range(0x1000):
    assert unpack(pack(p)) == (p&MASK)
assert 'MbReadPackedPad' in i
print('PASS: pass221 8-bit pad representation preserved through fixed-four/multilocal protocol')
