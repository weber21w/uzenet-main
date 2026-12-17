#!/usr/bin/env python3
"""Static budget check for the hunting SPI-RAM sprite stress path."""
from pathlib import Path
import argparse,re

ROOT=Path(__file__).resolve().parents[1]

def fail(msg): raise SystemExit('HUNT STRESS FAIL: '+msg)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--sprites',type=int,default=6)
    a=ap.parse_args()
    if not 1 <= a.sprites <= 10: fail('sprite count must be 1..10')

    inc=(ROOT/'data/generated/hunting/hunt_sprite.inc').read_text()
    mw=re.search(r'#define HUNT_SPRITE_W\s+(\d+)u',inc)
    mh=re.search(r'#define HUNT_SPRITE_H\s+(\d+)u',inc)
    ms=re.search(r'#define HUNT_SPRITE_SPAN\s+(\d+)u',inc)
    if not (mw and mh and ms): fail('generated sprite dimensions missing')
    w,h,span=map(lambda m:int(m.group(1)),(mw,mh,ms))
    bg=ROOT/'data/generated/hunting/HUNT_STRESS.hgr'
    if not bg.exists() or bg.stat().st_size!=7680: fail('HUNT_STRESS.hgr is not 7680 bytes')

    c=(ROOT/'hunting_stress.c').read_text()
    for token in ('restore_sprite','draw_sprite','SpiRamReadInto','SpiRamWriteFrom','SYNC_FLAG_FIELD'):
        if token not in c: fail(f'missing {token} in hunting_stress.c')

    # Worst case: all X offsets need the maximum byte span. Every sprite row
    # performs read+write to restore and read+write to draw.
    transactions=a.sprites*h*4
    payload=a.sprites*h*span*4
    wire=payload+transactions*4  # command + 3 address bytes per transaction
    spi_hz=28636360/2
    wire_ms=wire*8/spi_hz*1000
    sprite_flash=7*h*span
    print('Hunting sprite stress preflight: PASS')
    print(f'  moving sprites: {a.sprites}')
    print(f'  sprite: {w}x{h}, max {span} HGR bytes/row, 7 x-shift variants')
    print(f'  worst-case SPI transactions/frame: {transactions}')
    print(f'  framebuffer payload bytes/frame: {payload}')
    print(f'  SPI wire bytes incl. command/address: {wire}')
    print(f'  raw 14.318MHz SPI floor: {wire_ms:.3f} ms/frame (CPU overhead excluded)')
    print(f'  shifted sprite mask flash: {sprite_flash} bytes')
    if a.sprites>=9:
        print('  NOTE: 9-10 sprites are intentionally extreme; hardware overrun detector is authoritative.')

if __name__=='__main__': main()
