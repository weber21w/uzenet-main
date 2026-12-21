# Sprite coverage optimization

`tools/build_spi_assets.py` computes bounds and eight row occupancy masks for
each 8x8 piece, independently for all four flipped variants. Version 2 of the
external sprite record contains 32 pixel bytes, two packed bounds bytes and
eight mask bytes. Empty pieces have zero bounds and masks.

`DrawSprite()` clips to the visible bounds before enumerating destination
cells. It checks the source mask intersection before calling `Cache()`, skips
empty rows, and keeps the existing transparent blitter and drawing order.
Artwork and piece offsets stay unchanged. This removes conservative rectangle
allocations without moving any visible pixel. Multiple pieces touching a cell
continue to share one cache entry.

The metadata lives in SPI RAM beside the sprite pixels and fits the existing
64-byte staging buffer. Static SRAM stays at 3,614 bytes. The pack grows from
270,569 to 276,089 bytes, including 23,184 bytes of sprite records. Version 1
packs are explicitly rejected rather than interpreted with the wrong stride.

## Measurements

The comparison uses identical Quest and VS traces, assets, cache and blitter.
The baseline replaces only sprite traversal with the previous full 8x8 loop.

| Measurement | Full rectangles | Exact coverage |
| --- | ---: | ---: |
| Peak cache use in gameplay traces | 43 / 48 | 39 / 48 |
| Free entries at that peak | 5 | 9 |
| Destination-cell sum in coverage cases | 278,208 | 238,890 |
| Centered 14x14 ball at critical alignment | 9 | 4 |
| Background tile reads in mixed trace | 7,874,684 | 7,856,213 |
| SPI bytes read in mixed trace | 535,161,560 | 537,690,898 |
| SPI bytes written in mixed trace | 575,865,770 | 575,428,938 |

Coverage cases touch 14.1% fewer cells. The full trace reloads scenes frequently,
so those transfer totals include scene work as well as sprites. Metadata raises
total SPI reads by about 0.47%, despite fewer background reads and writebacks.
The principal benefit is cache headroom, not a general claim of faster drawing
or lower total transfer traffic. The 48-entry cache allocation is retained.

## Validation

The C fixture derives expected pixels and cell sets from original unflipped art,
independently of the generated metadata. It checks all 138 pieces, four flips,
all 64 sub-tile alignments, screen-edge clipping and ordered overlaps. It also
checks a completely empty piece, an irregular diagonal piece with empty cells
inside its bounds, and the four-piece ball example: 84,456 art cases in total.
Every allocated cell must contain an opaque pixel; all expected pixels must
match, including pixels beneath transparent parts of later pieces.

The normal screen oracle additionally compares 844 complete snapshots against
original RGB332 art: 19,445,760 pixels with no differences. The linked assembly
check covers 204 blits, 12 flush cases and all 144 diagnostic scanlines.

The final AVR replay verifies another 207,360 actual scanout pixels, including
door opening, heart collection, pause and resume, with no missed frames. Its
60-frame mixed-patrol timing sample peaks at 168,101 preparation cycles
(previous build: 168,159). The paired AVR test passes both rounds, audio,
loss recovery and cancel/rejoin with zero UART overruns or missed play frames
and at least 276 bytes of measured stack headroom. Timer expiration is
accelerated in that network fixture, as described in `UZENET.md`.

The local build-2 receipt is `release-build2.json`; detailed reports are under
`build/sprite-optimization-build2/`. Physical hardware testing remains pending.

```sh
python tools/build_spi.py
python tools/test_spi_backend.py
python tools/compare_sprite_cache.py
python tools/test_spi_instructions.py
```

The two host compositor commands accept `--out PATH` for scratch output. On
Linux/WSL, `TMPDIR=/dev/shm` and `--out /dev/shm/molemania-spi-tests` avoid writing
large snapshot sets to the Windows drive. Use the same output directory for
the test and comparison. Run both commands and copy their JSON reports in the
same WSL session: RAM scratch disappears when the distribution shuts down.
AVR emulator tests also accept `--out PATH`.
