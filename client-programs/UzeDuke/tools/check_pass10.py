#!/usr/bin/env python3
from pathlib import Path
import re, math
root=Path(__file__).resolve().parents[1]
src=(root/'UzeDuke.c').read_text()
mk=(root/'default'/'Makefile').read_text()
sl=(root/'SerialLink.c').read_text()
kh=(root/'keyboard.h').read_text()
kc=(root/'keyboard.c').read_text()

assert '#define DOOM_ANGLE_MASK 1023u' in src
assert 'uint16_t angle;' in src
assert '(uint8_t)(p->angle+2u)' not in src
assert 'view_shear_px - yoff' in src
assert 'doom_poll_controller' in src and 'MOUSE_SIGNATURE' in src
assert 'DoomKeyboardGetState' in src and 'DoomKeyboardGetState' in kc
assert 'LinkChat_TakeOutgoingByte' in src and 'LinkChat_ReceiveByte' in src
assert '#define SERIAL_TX_PACKET_MAX 8' in sl
assert 'packet[6] = ackAndChat' in sl
assert '-DCONTROLLERS_VSYNC_READ=0' in mk
assert '-DWITH_LINK_CHAT=1' in mk
assert 'keyboard.o' in mk
assert 'DOOM_KB_FWD' in kh and 'DOOM_KB_LOOK_UP' in kh
for name in ('doom_map_e1m1.h','doom_map_e1m3.h','doom_map_map01.h','doom_map_map07.h'):
    assert (root/'maps'/name).is_file(), name

# The implementation interpolates the 256-step 8.8 source.  An idealized
# quantized source gives a conservative sanity check on the added phase bits.
tab=[round(math.sin(2*math.pi*i/256)*256) for i in range(256)]
maxerr=0
for a in range(1024):
    b=a>>2; f=a&3; v0=tab[b]
    if f:
        v1=tab[(b+1)&255]; d=v1-v0
        v=v0+((d*f+2)//4 if d>=0 else -(((-d)*f+2)//4))
    else: v=v0
    ideal=round(math.sin(2*math.pi*a/1024)*256)
    maxerr=max(maxerr,abs(v-ideal))
assert maxerr<=1, maxerr
print('PASS: pass10 structure; 1024-step sine max error',maxerr)
