# MECC Oregon Trail Hunting Engine (`$E003`)

Current status (Pass90): complete logical port with7500 matched actual AVR ticks.
Original partial-raster/variable instruction timing remains an accepted platform
adaptation. See RESIDENT_HUNTING.md and ../PASS90_HUNTING.txt. The following
Pass43 implementation narrative is historical; its partial-port checklist is
superseded by the current evidence.

## Provenance

The original Disk 1 resident `&HUNT` wrapper at `$8A9A` switches the Apple II
language card with two accesses to `$C083` and calls `$E003`.  An AppleWin save
state taken while the original Oregon Trail hunting code was resident preserved
the complete `$D000-$FFFF` language-card RAM.  The project keeps that recovered
image as:

- `reference/recovered/hunt_lc_d000_ffff.bin` — 12,288 bytes
- SHA-256 `5a2a820c89b3c7d3fa9ef4332504e762811c4d2719123a7b0a1d181bed859eb0`

The engine entry is:

```asm
E003  4C 98 E0   JMP $E098
```

The independently preserved `$E000-$FFFF` slice is
`reference/recovered/hunt_engine_e000_ffff.bin`.

## Public parameter block

`HUNT.LIB` invokes:

```basic
& HUNT,Z,LM > 3 AND LM < 13,LM > 6,LM < 7,1,ZO,L,Z
```

The engine copies the first two bytes to `$EDF1/$EDF2` as ammunition.  Arguments
2-4 extend the region-eligible animal list; argument 5 changes the spawn
threshold; argument 6 is the `ZO` terrain region.  On exit `$EDF5/$EDF6` are
written back as raw hunt score and the updated ammunition is returned in the
first two bytes.

The BASIC wrapper then applies its original meat/carry rules.  Those rules stay
outside `hunting_game.c` in `startup_flow.c`.

## Animal class table — `$E068`

Each class is eight bytes:

`moveDelayBase, moveDelayRandom, meatBase16, meatRandom16, width, height`

| Class | Delay | Raw meat result | Size |
|---|---:|---:|---:|
| 0 | 3 + random(0..4) | 100 + random(0..40) | 28x20 |
| 1 | 3 + random(0..8) | 200 + random(0..200) | 28x14 |
| 2 | 11 + random(0..4) | 1700 + random(0..300) | 28x17 |
| 3 | 3 + random(0..4) | 120 + random(0..30) | 28x18 |
| 4 | 3 + random(0..4) | 2 + random(0..8) | 21x10 |
| 5 | 3 + random(0..4) | 3 + random(0..4) | 21x8 |

The first three sprite groups are visually deer, bear, and buffalo.  The smaller
classes are deliberately referred to by class number here until their original
semantic labels are proved from source rather than inferred from appearance.

Classes 3, 4 and 5 are always in the eligible list.  Arguments 2, 3 and 4 append
classes 0, 1 and 2 respectively.

## Animal slots, spawning and movement

The main engine loop processes exactly two animal slots (`CMP #$02`).  Before
four successful hits, an inactive slot attempts a spawn only when the original
random comparison passes.  With the normal HUNT.LIB argument 5 equal to 1, the
threshold is 2 out of 1000.  A failed attempt receives an odd retry countdown
from 1, 3, 5 or 7 ticks.  After four successful hits, no new animal is spawned.

A spawned animal:

- chooses one eligible class;
- enters from either `x=-width` moving +4 or `x=280` moving -4;
- starts with vertical velocity -2..+2;
- chooses a legal random y position;
- cycles three recovered animation frames.

The original `$E818-$E934` collision/revectoring path is only partially
translated in Pass 43 and remains authenticity item A027.

## Hunting duration

Initialization writes `$09C4` to `$EDF4:$EDF3`, i.e. 2500 engine ticks.  Pass 43
preserves a 2500-tick logical schedule but spreads it over an approximate 1200
Uzebox frames.  The original Apple II cycle cadence still needs measurement.

## Hunter controls and sprites

Hunter direction order is:

`E, NE, N, NW, W, SW, S, SE`

Direction vectors from `$E006/$E016` are:

```text
DX: +2 +2  0 -2 -2 -2  0 +2
DY:  0 -1 -1 -1  0 +1 +1 +1
```

The direction-to-sprite table at `$E03E` is:

```text
87 84 01 04 07 0A 0D 8A
```

The high bit requests horizontal flip.  Animation offsets at `$E046` are
`0,1,0,2`.  This resolves to 15 original 21x28 hunter frames in the `$F780`
sprite bank.

Keyboard behavior recovered from `$EC21-$ED1D`:

- RETURN toggles walking;
- SPACE fires;
- novice arrow keys rotate aim one direction step;
- expert direct-aim keys are stored at `$ED1E` in direction order:

```text
; P O I K , . /
```

laid out as:

```text
I O P
K   ;
, . /
```

Joypad controls in the Uzebox port are platform additions, not original behavior.

## Sprite storage

The engine selects three banks in `$E537`:

- `$F780` — hunter sprites;
- `$D000` — animal sprites;
- `$D430` — scenery sprites.

Pointer entries are relative to the bank.  A sprite record starts with byte
width and height followed by row-major Apple HGR bytes.  `tools/build_hunt_engine_assets.py`
extracts the exact hunter/animal frames into
`data/generated/hunting/hunt_engine_assets.inc`.

## Historical Pass43 remaining-work checklist

To close A027 completely:

1. port the recovered Apple II RNG at `$F552-$F5C5`;
2. extract and reproduce the `$D430` scenery selection/placement from
   `$E2A7-$E45E`;
3. translate projectile flight/hit logic rooted at `$E6F3/$E9BA`;
4. translate the full collision/revectoring path `$E818-$E934`;
5. measure and match original engine/walk timing;
6. reproduce the speaker gunshot effect;
7. recover the original instruction-page key illustrations.
