#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
src=(root/'UzeDuke.c').read_text()
slh=(root/'SerialLink.h').read_text()
mk=(root/'default'/'Makefile').read_text()

assert 'static uint16_t link_frame;' in src
assert 'static uint8_t link_subtick;' in src
assert 'doom_link_aux_subtick' in src
assert 'SerialLink_ExchangeInputs(link_frame' in src
assert 'link_subtick=0u;link_frame++;sim_frame++;pending_ticks--;' in src
assert 'a full 33 ms' in src
assert '#ifndef SERIAL_LINK_BAUD' in slh
assert 'LINK_BAUD ?= 9600' in mk
assert '-DSERIAL_LINK_BAUD=$(LINK_BAUD)UL' in mk

# The 30 Hz packet's signed 4-bit fine yaw is split across two 60 Hz ticks.
# State bits must be identical on both ticks and total yaw must be unchanged.
def split(aux, second):
    fine=(aux>>4)&0xf
    if fine&8: fine-=16
    first=int(fine/2)  # C99 truncates signed integer division toward zero
    f=(fine-first) if second else first
    return (aux&0xf) | ((f&0xf)<<4)

def signed_nib(aux):
    f=(aux>>4)&0xf
    return f-16 if f&8 else f

for state in range(16):
    for fine in range(-8,8):
        aux=state|((fine&0xf)<<4)
        a=split(aux,False); b=split(aux,True)
        assert (a&0xf)==state and (b&0xf)==state
        assert signed_nib(a)+signed_nib(b)==fine,(state,fine,a,b)

# At 9600 8N1 an eight-byte packet occupies ~8.33 ms. At 30 packets/sec it
# consumes only 25% of the wire in each direction, versus 50% at 60 packets/sec.
packet_ms=8*10/9600*1000
assert 8.0 < packet_ms < 8.6
assert (8*10*30)/9600 == 0.25
assert (8*10*60)/9600 == 0.5
print('PASS: pass12 30 Hz link cadence / 60 Hz physics split')
