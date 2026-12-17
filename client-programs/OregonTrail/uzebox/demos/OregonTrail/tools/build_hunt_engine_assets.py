#!/usr/bin/env python3
"""Extract exact Oregon Trail hunting tables/sprites from recovered LC RAM.

The source image is an AppleWin language-card snapshot taken from the original
1985 disk while HUNT's $E003 engine was resident.  Nothing in this generated
include is reconstructed from a screenshot.
"""
from pathlib import Path
import hashlib

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'reference/recovered/hunt_lc_d000_ffff.bin'
OUT=ROOT/'data/generated/hunting/hunt_engine_assets.inc'
BASE=0xD000
b=SRC.read_bytes()
if len(b)!=0x3000:
    raise SystemExit(f'expected 12288-byte D000-FFFF dump, got {len(b)}')

def u8(a): return b[a-BASE]
def sprite(base,i):
    lo=u8(base+2*i); hi=u8(base+2*i+1)
    ptr=base+lo+((hi&0x3f)<<8)
    wb=u8(ptr); h=u8(ptr+1)
    data=bytes(u8(ptr+2+j) for j in range(wb*h))
    return wb,h,data,hi&0xc0,ptr

# $E068: move-delay base/range, raw-meat base/range, pixel width/height.
rec=[]
for i in range(6):
    a=0xE068+i*8
    rec.append((u8(a),u8(a+1),u8(a+2)|(u8(a+3)<<8),
                u8(a+4)|(u8(a+5)<<8),u8(a+6),u8(a+7)))
expected=[
    (3,4,100,40,28,20),
    (3,8,200,200,28,14),
    (11,4,1700,300,28,17),
    (3,4,120,30,28,18),
    (3,4,2,8,21,10),
    (3,4,3,4,21,8),
]
if rec!=expected: raise SystemExit(f'animal table mismatch: {rec}')

animals=[]
for species in range(6):
    frames=[]
    for f in range(3):
        wb,h,d,flags,ptr=sprite(0xD000,species*3+f+1)
        if wb*7!=rec[species][4] or h!=rec[species][5]:
            raise SystemExit(f'animal {species}/{f} dimensions {(wb*7,h)}')
        frames.append((wb,h,d,flags,ptr))
    animals.append(frames)

hunters=[]
for i in range(1,16):
    wb,h,d,flags,ptr=sprite(0xF780,i)
    if (wb,h)!=(3,28): raise SystemExit(f'hunter {i} dimensions {(wb,h)}')
    hunters.append((wb,h,d,flags,ptr))

sha=hashlib.sha256(b).hexdigest()
lines=[
    '/* AUTO-GENERATED from recovered original Apple II hunting LC RAM. */',
    f'/* Source SHA-256: {sha} */',
    '#include <avr/pgmspace.h>',
    '#define HUNT_ORIG_SPECIES 6u',
    '#define HUNT_ORIG_ANIMAL_FRAMES 3u',
    '#define HUNT_ORIG_HUNTER_FRAMES 15u',
    '#define HUNT_ORIG_HUNTER_W 21u',
    '#define HUNT_ORIG_HUNTER_H 28u',
    '#define HUNT_ORIG_HUNTER_STRIDE 3u',
]

def arr8(name,vals):
    lines.append(f'static const uint8_t {name}[HUNT_ORIG_SPECIES] PROGMEM={{'+','.join(f'{v}u' for v in vals)+'};')
def arr16(name,vals):
    lines.append(f'static const uint16_t {name}[HUNT_ORIG_SPECIES] PROGMEM={{'+','.join(f'{v}u' for v in vals)+'};')

arr8('hunt_orig_delay_base',[r[0] for r in rec])
arr8('hunt_orig_delay_rand',[r[1] for r in rec])
arr16('hunt_orig_meat_base',[r[2] for r in rec])
arr16('hunt_orig_meat_rand',[r[3] for r in rec])
arr8('hunt_orig_animal_w',[r[4] for r in rec])
arr8('hunt_orig_animal_h',[r[5] for r in rec])
arr8('hunt_orig_animal_stride',[(r[4]+6)//7 for r in rec])

# 4 bytes*20 rows is the largest animal frame. Frames are padded only so C can
# address them with a fixed stride; the meaningful dimensions come from E068.
lines.append('#define HUNT_ORIG_ANIMAL_FRAME_BYTES 80u')
lines.append('static const uint8_t hunt_orig_animals[HUNT_ORIG_SPECIES][HUNT_ORIG_ANIMAL_FRAMES][HUNT_ORIG_ANIMAL_FRAME_BYTES] PROGMEM={')
for frames in animals:
    lines.append('  {')
    for wb,h,d,flags,ptr in frames:
        dd=d+bytes(80-len(d))
        lines.append('    {'+','.join(f'0x{x:02X}' for x in dd)+'},')
    lines.append('  },')
lines.append('};')

lines.append('#define HUNT_ORIG_HUNTER_FRAME_BYTES 84u')
lines.append('static const uint8_t hunt_orig_hunter[HUNT_ORIG_HUNTER_FRAMES][HUNT_ORIG_HUNTER_FRAME_BYTES] PROGMEM={')
for wb,h,d,flags,ptr in hunters:
    lines.append('  {'+','.join(f'0x{x:02X}' for x in d)+'},')
lines.append('};')

# $E03E.  Values are 1-based sprite IDs.  High bit requests horizontal flip.
base_ids=[u8(0xE03E+i)&0x7f for i in range(8)]
flip=[1 if u8(0xE03E+i)&0x80 else 0 for i in range(8)]
lines.append('static const uint8_t hunt_orig_hunter_base[8] PROGMEM={'+','.join(str(v) for v in base_ids)+'};')
lines.append('static const uint8_t hunt_orig_hunter_flip[8] PROGMEM={'+','.join(str(v) for v in flip)+'};')
lines.append('static const uint8_t hunt_orig_walk_frame_offset[4] PROGMEM={'+','.join(str(u8(0xE046+i)) for i in range(4))+'};')
# $ED1E: direction order E,NE,N,NW,W,SW,S,SE.
keys=[u8(0xED1E+i) for i in range(8)]
lines.append('static const uint8_t hunt_orig_expert_keys[8] PROGMEM={'+','.join(repr(chr(v)) for v in keys)+'};')
# $E006/$E016 exact signed hunter direction vectors.
def signed(v): return v-256 if v>=128 else v
lines.append('static const int8_t hunt_orig_dir_dx[8] PROGMEM={'+','.join(str(signed(u8(0xE006+i))) for i in range(8))+'};')
lines.append('static const int8_t hunt_orig_dir_dy[8] PROGMEM={'+','.join(str(signed(u8(0xE016+i))) for i in range(8))+'};')

OUT.write_text('\n'.join(lines)+'\n')
print(f'wrote {OUT} from {SRC.name} ({sha})')
