# Lix level conversion notes

The supplied Lix archive states in `doc/copying.txt` that its code, graphics and
levels are CC0. MegaLemmings preserves title/author metadata and converts source art
to its fixed 16-color framebuffer palette.

## Pass 26 scope

The converter scans the same 874 files under `levels/tutorial` and
`levels/single`. Under the current conservative mechanics rules, **532 solo
levels pass**. Pass 26 preserves all 396 Pass 25 selector positions, appends 136
newly compatible source indices, and keeps EEPROM completion identity keyed to
stable `sourceIndex`. Hidden network level `Invertislands` is entry 533 and is
not exposed by the solo selector.

Map dimensions are no longer a rejection reason. Exact 1/2-scale source geometry
is retained up to the v8 coordinate envelope of 2047x1023, which covers the
complete bundled Lix source set. The accepted set reaches 1280 pixels wide,
1000 pixels tall, and 630,500 pixels in a single level (`Run Forrest!`, 650x970).

The parser understands all 14 assignable Lix skills: classic eight plus Walker,
Jumper, Runner, Platformer, Batter, and Cuber. Permanent `.W` water/acid/lava and
`.F` fire/laser/sawblade gadgets are supported. `.T` triggered traps/flingers
remain excluded. Other current exclusions are torus topology, source timers,
populations above 60, and gadget arrangements beyond four hatches/four exits.
Tile groups are supported. Unlimited skill values (`-1`) become 99 uses.

The full scan, including rejected candidates/reasons, is retained in
`tools/MegaLemmings_compatible_scan.json`.

## UZLP v8 stored streams

UZLP v8 keeps the 32-byte header and 144-byte directory entry, but streams are
variable-sized and dimension-aware:

1. `V8C1` 4bpp visual stream: 48x16 preview, random-access 64x64 chunk directory, individually PackBits-compressed chunks
2. PackBits-compressed 8x8-tiled 1bpp mutable solidity
3. sparse nonempty 8x8 steel records
4. hazard tile lookup plus sparse records containing 2bpp hazard type and hazard visual mask

The complete visual world remains on SD. Runtime keeps a 256x128 4bpp visual
cache in SPI RAM. Mutable solidity remains resident for the whole map, so terrain
edits and physics never require SD reads. Steel and hazards are compact resident
metadata. This removes map area/aspect ratio from steady-state rendering cost.

Directory metadata now carries 16-bit height and 10-bit hatch/exit Y while
remaining 144 bytes. `sourceIndex` remains stable for solo EEPROM completion;
`0xffff` identifies the hidden link-only entry.
