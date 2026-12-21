# Packed edge-pixel extraction (local, unpublished)

The compositor's odd leading/trailing pixel helper now selects the source
nibble with `SWAP`, then selects its two-bit pair with at most two shifts.
Previously it looped over each preceding pair. All four phases improve:

| Source phase | Cycles saved per edge pixel |
| --- | ---: |
| 0 | 13 |
| 1 | 9 |
| 2 | 3 |
| 3 | 1 |

The linked helper averages 13.8% fewer cycles over the exhaustive comparison.
This measures the complete edge helper, including palette lookup, destination
blending, pointer advancement and return. It is not a whole-render gain.
The unchanged packed-pair blitter still handles the interior pixels.

`tests/check_edge_pixels.py` compares the previous and current linked AVR
instructions for every source byte, all four phases, both facings and both
destination nibbles: 4,096 cases. An independent two-bit extraction oracle
checks the pixel, transparent preservation, exact memory writes, source and
destination advancement, and the AVR ABI. Neither version touches SPI or
interrupt control. The existing 4,800 compositor cases additionally exercise
real poses, clipped spans, steel/blood overlays, and foreground occlusion.

Matched traces contain 48 render calls after two warmups, in the same workload
order as the preceding ROM. Actual `ComposeSpan` entry hits identify fresh
composition; cached backbuffer swaps are excluded from the means:

| Workload | Previous mean | Current mean | Composed / cached swaps |
| --- | ---: | ---: | ---: |
| Moving fighters | 23.184 ms | 23.505 ms | 26 / 22 |
| Sword wound | 19.777 ms | 19.751 ms | 48 / 0 |
| Living fighters with camera offsets | 23.851 ms | 23.810 ms | 26 / 22 |
| Controlled pose changes | 28.896 ms | 29.057 ms | 48 / 0 |

These measurements show no consistent whole-render improvement. They include
interrupts, audio, SPI/raster guards and publication waits, and are sensitive
to raster phase. Moving and pose-changing traces are slightly slower despite
the cheaper pixel helper. This change is retained for its verified CPU and
flash savings; steady fresh 50 Hz rendering remains unfinished.

Flash usage falls six bytes to 61,388 / 61,440, leaving 52. Static SRAM remains
3,620 / 4,096; SPI reservations remain 130,441 / 131,072. No buffers, transfers,
asset changes, or gameplay changes were introduced. The public ROM is unchanged.

Final matching-ROM evidence is recorded in `build/asm-edge-render-summary.json`
by `tools/summarize_asm_edges.py`.

The final ROM passes 113 actual-AVR gameplay cases, all five stage pixel
comparisons, menus/HUD, endings, death/drag/blood cleanup, all 24 complete effect
waveforms across both lanes, five settled two-console network checks, and 864
mixer paths. No raster deadline misses or music/effect underruns were observed.
The stack watermark remains 330 bytes used with 146 untouched. Physical
hardware was not tested.
