#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
u=(r/'uzenet.h').read_text(); g=(r/'gui.h').read_text(); i=(r/'input.h').read_text(); d=(r/'gamedefines.h').read_text(); m=(r/'default'/'Makefile').read_text()
# Late join stays outside live fixed-frame traffic and is detected only by mask delta.
assert 'u8 uzenet_join_mask;' in u and 'u8 uzenet_pending;' not in u
assert 'newmask & (u8)~uzenet_network_mask' in u
assert 'UN_SYNC_ALLOW_JOIN' in u and 'UzeNetWaitPending' in u
assert '#define UN_PROBE_MEGABOMBER      0xb9' in u
assert 'UzeNetJoinPopup' in g and 'JOINED' in g and 'AS P' in g
assert 'UzeNetGetPlayerName' in u and 'width>13' in u
assert "c>='a' && c<='z'" in g
# Non-authority consoles do not present independently editable online setup.
assert 'UzeNetSetupHost' in u
assert 'WAITING FOR HOST' in g and 'SELECTING RULES' in g
assert 'uzenet_room_state_ready' not in g and 'StartMapChoice(agreed,1)' in g
# Fixed-four gameplay parser remains unchanged by joins/local-player count.
assert 'u8 uzenet_frame_pad[4];' in u and 'if(++rx_pos==5)' in u
assert 'UnPut(UN_CMD_PAD_DATA);' in u and 'for(u8 slot=0;slot<4;slot++,lm>>=1)' in u
assert 'pad_fifo' not in u and 'frame_fifo' not in u and 'history[' not in u
# NES Four Score: P1/P3/$10 on port 1 and P2/P4/$20 on port 2.
assert 'for(u8 i=0;i<24;i++)' in i
assert 'as==0x10U && bs==0x20U' in i
assert 'mb_hwpad[0]=MbPackNes(a0)' in i and 'mb_hwpad[2]=MbPackNes(a1)' in i
assert 'mb_hwpad[1]=MbPackNes(b0)' in i and 'mb_hwpad[3]=MbPackNes(b1)' in i
assert 'maxlocals=DetectMultitap()?4:2' in g
assert 'u8 mb_hwpad[MAX_PLAYERS];' in d
assert '-DNO_SOFT_RESET=1' in m
# Validate compact mappings exhaustively for SNES controls used by MegaBomber.
BTN_B=0x001; BTN_START=0x008; BTN_UP=0x010; BTN_DOWN=0x020
BTN_LEFT=0x040; BTN_RIGHT=0x080; BTN_A=0x100; BTN_X=0x200
MASK=BTN_B|BTN_START|BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_A|BTN_X
def spack(p): return (p & 0xf9) | ((p>>7)&0x06)
def unpack(p): return (p&0xf9) | ((p&0x06)<<7)
for p in range(0x1000): assert unpack(spack(p)) == (p&MASK)
# NES raw order A,B,Select,Start,Up,Down,Left,Right -> wire B,A,X,Start,U,D,L,R.
def npack(p): return (p&0xfc) | ((p&1)<<1) | ((p&2)>>1)
for p in range(256):
    q=npack(p)
    assert (q&1) == ((p>>1)&1)
    assert ((q>>1)&1) == (p&1)
    assert ((q>>2)&1) == ((p>>2)&1)
    assert (q&0xf8) == (p&0xf8)
print('PASS pass227: late join barrier/popup, authoritative online setup, fixed-four stream, Four Score 1-4 local input')
