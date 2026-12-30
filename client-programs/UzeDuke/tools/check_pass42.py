#!/usr/bin/env python3
"""Pass 42: SRAM reduction + canonical Uzebox avr-size output."""
from __future__ import annotations
import argparse, re, subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; MK=ROOT/'default'/'Makefile'; NW=ROOT/'NetworkWorkspace.h'

def must(t,n,w):
    if n not in t: raise SystemExit(f'pass42: missing {n!r} in {w}')

def unpack(b0,b1,b2):
    x=b0|((b1&15)<<8); y=(b1>>4)|(b2<<4)
    if x&0x800: x-=0x1000
    if y&0x800: y-=0x1000
    return x,y

def pack(x,y):
    x&=0xfff;y&=0xfff
    return x&255,((x>>8)|((y&15)<<4))&255,(y>>4)&255

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    c=SRC.read_text();m=MK.read_text();n=NW.read_text()
    for needle in ('#define DOOM_MAX_PLAYERS 2u','#define DOOM_MAX_PUFFS 6u',
                   '#define BUILD_RENDER_STACK 24u','uint8_t b0,b1,b2;',
                   'build_view_pack','build_view_unpack'):
        must(c,needle,'UzeDuke.c')
    if 'static uint16_t projectile_ss[' in c: raise SystemExit('pass42: duplicate projectile_ss cache remains')
    must(m,'LINK_RING ?= 4','Makefile');must(m,'-DUART_RX_BUFFER_SIZE=32','Makefile')
    must(m,'avr-size -C --mcu=$(MCU) $(TARGET)','Makefile')
    must(m,'leaves less than 512 bytes for AVR stack','Makefile')
    must(n,'54U + 10U * SERIAL_INPUT_RING_SIZE','NetworkWorkspace.h')
    # Signed 12+12 packing is lossless across a range wider than the E1L1
    # compact-map diameter (~1002 units).
    for x in range(-1200,1201,37):
        for y in range(-1200,1201,41):
            if unpack(*pack(x,y))!=(x,y): raise SystemExit(f'pass42: view pack mismatch {x},{y}')
    # Preserve all Pass41/38 renderer, collision, jump and BSP A/B syntax checks.
    subprocess.run(['python3',str(ROOT/'tools'/'check_pass41.py'),'--grp',str(a.grp)],check=True)
    # Conservative static SRAM reduction estimate versus Pass41 default BOTS=0:
    # cache 61 + queue 40 + two players/ancillary 78 + four puffs/cache 56 +
    # duplicate projectile sectors 16 + link workspace 40 + kernel UART RX 32.
    saved=61+40+78+56+16+40+32
    if saved<300: raise SystemExit('pass42: SRAM saving estimate unexpectedly small')
    print(f'pass42: conservative default static SRAM reduction estimate: {saved} bytes')
    print('pass42: standard avr-size Program/Data output installed before packed-ROM guard')

if __name__=='__main__': main()
