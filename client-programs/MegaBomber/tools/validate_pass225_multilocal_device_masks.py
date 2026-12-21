#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
u=(r/'uzenet.h').read_text(); i=(r/'input.h').read_text(); g=(r/'gui.h').read_text(); b=(r/'bootfs.c').read_text(); e=(r/'engine.h').read_text()
assert "'M'" in u and 'UnWaitMask' in u
assert 'u8 uzenet_network_mask;' in u and 'u8 uzenet_local_mask;' in u
assert 'uzenet_slot' not in u
assert '#define UN_CMD_SET_LOCAL_COUNT   0x2c' in u
assert 'UnPut(UN_CMD_SET_LOCAL_COUNT); UnPut(local_count);' in u
assert 'UzeNetConnect(u8 local_count)' in u
assert 'u8 uzenet_frame_pad[4];' in u
assert 'UnPut(UN_CMD_PAD_DATA);' in u
assert 'for(u8 slot=0;slot<4;slot++,lm>>=1)' in u
assert 'u8 lm=uzenet_local_mask;' in u and 'if(lm&1U)' in u
assert 'if(++rx_pos==5)' in u
assert 'UzeNetSlotsFromMask' in u and 'playerslots=UzeNetSlotsFromMask(uzenet_network_mask);' in u
assert 'UzeNetLocalPlayersMenu' in g and 'maxlocals=DetectMultitap()?4:2' in g
assert 'if(!uzenet_active)' in g
assert 'u8 nm=uzenet_network_mask;' in i and 'if(nm&1U)' in i
assert 'uzenet_frame_pad[slot]' in i
assert '#define MB_RESUME_VER  9U' in b and 'net_local_mask' in b
assert 'resume_net_local_mask' in e
# INFO remains absent from the minimal MB client. PLAYER_NAME is now intentionally
# present only for the bounded post-sync "NAME JOINED / AS P#" popup.
assert '#define UN_CMD_INFO' not in u
if 'UN_CMD_PLAYER_NAME' in u:
    assert 'UzeNetGetPlayerName' in u and 'width>13' in u
assert 'pad_fifo' not in u and 'frame_fifo' not in u and 'history[' not in u
BTN_B=0x001; BTN_START=0x008; BTN_UP=0x010; BTN_DOWN=0x020
BTN_LEFT=0x040; BTN_RIGHT=0x080; BTN_A=0x100; BTN_X=0x200
MASK=BTN_B|BTN_START|BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_A|BTN_X
def pack(p): return (p & 0xf9) | ((p>>7)&0x06)
def unpack(p): return (p&0xf9) | ((p&0x06)<<7)
for p in range(0x1000): assert unpack(pack(p)) == (p&MASK)
print('PASS: !M masks, 1-4 local-capable UI, fixed-four vectors, device-mask resume, bounded join-name request')
