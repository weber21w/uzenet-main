# Pass 26 - streamed world, full Lix dimension envelope

Pass 26 removes map dimensions as a MegaLemmings curation restriction while retaining
128 KiB SPI RAM, the 96x64 visible framebuffer, and the 60-lemming crowd limit.

## Why the fixed canvas had reached its limit

Pass 25 kept visual, solid, steel, and hazard planes for the complete 608x200
world resident in SPI RAM. That is fast, but the collision-side planes alone
cost one half-byte per world pixel. With the repeat framebuffer and full
lemming state reserved, a fully resident world tops out around 123,000 pixels.
The Lix source set contains maps far beyond that aspect/area envelope, including
half-scale geometries as large as 1280 pixels wide, 1000 pixels tall, and the
650x970 `Run Forrest!` map (630,500 pixels).

## Pass 26 world representation

The mutable physics plane is now an 8x8-tiled 1bpp solid map. It occupies bank 1
first and may spill into bank 0. Steel is a sorted sparse list of nonempty 8x8
tiles. Hazard data uses a per-tile lookup plus records containing 2bpp hazard
kind and a visual-preservation mask. The immutable 4bpp source artwork remains
in the SD dependency as independently compressed 64x64 chunks.

A 256x128 4bpp visual cache occupies 16 KiB at the top of SPI bank 0 immediately
below the 600-byte full LemState store. Normal rendering still reads only the
96x64 viewport from SPI RAM. Crossing a 128x64 camera cache boundary reloads up
to eight 64x64 source-art chunks from SD, then reapplies current mutable solid
terrain and hazard visuals. Terrain edits patch the resident solid tile and the
visual cache when the edit is currently visible; future cache fills reconstruct
the edited appearance from the live solid plane.

```text
SPI bank 1
0000-FFFF  first 64 KiB of mutable 8x8-tiled 1bpp solid plane

SPI bank 0
0000-0BFF  3072-byte video repeat framebuffer
0C00-....  solid overflow, then sparse steel, then hazard lookup/records
....-BDA7  remaining variable world-data space
BDA8-FDA7  256x128 4bpp visual cache (16384 bytes)
FDA8-FFFF  60 x 10-byte full LemState (600 bytes)
```

The largest source map's tiled solid plane is 80,032 bytes. The accepted pack is
runtime-validated against the bank-0 boundary so steel/hazard data cannot overlap
the visual cache.

## Physics cost

Pass 25 physics frequently fetched a complete vertical collision column. That
would become expensive on a 1000-pixel-tall level. Pass 26 instead uses a
10-byte local `WorldSolidProbe` containing one tile index and eight row masks.
Repeated nearby collision tests reuse the same 8-byte tile. Large map height
therefore does not lengthen walking/falling collision reads and stack usage no
longer scales with world height.

This change should also reduce peak SPI traffic in 50-60-lemming scenes. The
occasional stray scanline reported on hardware with a large crowd is therefore
more likely to improve than worsen, although hardware timing remains the final
check.

## Coordinates without AVR render-pool growth

The compact render pool remains 60 x 4 bytes = 240 AVR bytes. Its four bytes are
repacked as:

- X: 11 bits (0..2047)
- Y: 10 bits (0..1023)
- state: 4 bits
- direction: 1 bit
- frame: 2 bits
- bomber, pending basher, open floater, runner: 4 bits

`LEM_UNUSED` doubles as the inactive marker. Bomber blink phase is derived from
the global visual clock rather than stored per render record. Host regressions
exercise slot 59 at X=1176 and Y=920.

Camera Y is widened to 16 bits. The extra persistent byte is reclaimed by
unioning the level-selector mouse accumulator with the two link-result score
bytes, which are never live in the same mode. The LevelMeta v8 repack likewise
keeps its prior footprint while adding 10-bit gadget Y and 16-bit level height.

## Pack format v8

UZLP remains a 32-byte header with 144-byte directory entries, but version 8
stores actual per-level dimensions instead of fixed-canvas streams:

1. `V8C1` visual stream: preview, random-access 64x64 chunk directory, compressed chunks
2. PackBits-compressed 8x8-tiled solid plane
3. sparse steel-tile records
4. hazard tile lookup + sparse hazard records

The same 874 tutorial/single source candidates are scanned. With map size no
longer excluded, 532 solo levels pass the existing conservative mechanics
policy, up from 396 in Pass 25. The first 396 selector positions are preserved;
136 newly compatible levels are appended. Hidden 30+30 `Invertislands` remains
the final link entry, for 533 UZLP entries total.

Current accepted-set extremes include:

- widest accepted: `Brute Fours`, 1280x200
- tallest accepted: `feLIX Baumgartner saves the day!`, 320x1000
- largest area: `Run Forrest!`, 650x970 = 630,500 pixels
- 76 solos wider than 608
- 68 solos taller than 200
- 23 solos use all 60 lemmings

No source level is rejected for dimensions anymore.

## What still prevents all 874 levels

The remaining 342 rejected sources are excluded by gameplay semantics, with
reasons overlapping:

- triggered/trap gadgets: 181
- population above 60: 89
- torus/wraparound topology: 61
- gadget count/representation beyond the current four hatches/four exits: 44
- timed levels: 35

Single-reason rejections are 138 trap, 52 population, 44 torus, 20 gadget, and
29 timer levels. Thus map storage is no longer the obstacle to a full Lix set;
future compatibility work is now entirely mechanics/representation work.
