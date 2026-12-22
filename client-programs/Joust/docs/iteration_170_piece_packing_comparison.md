# Iteration 170: offline per-piece packing comparison

The production ROM remains v1 development build 41, unchanged and unpublished.
No game, kernel, audio or firmware source was changed in this comparison.

`tools/compare_piece_packing.py` loads the native subset of generated source
graphics and the actual sprite asset manifest, including the native descriptor's
shared enemy mount. It compares 136 frames in 20 categories at every 8x8
sub-tile placement and both horizontal flips: 17,408 frame cases per policy.
Every nontransparent source pixel is kept at its original screen position;
transparent pixels leave earlier pieces intact. Piece order is preserved.

Three policies are compared:

- Original layout.
- Inward packing: left/right and top/bottom pieces move their artwork to the
  outward source edge, with the opposite drawing offset, as in the proposal.
  Single-piece axes retain their current origin.
- Best static shift: each used source tile chooses the legal horizontal shift
  with the lowest aggregate pair-span instruction count over all alignments
  and flips. Every legal vertical shift ties after the current occupied-row
  pruning, so zero Y shift is retained. Ties prefer the smallest X shift.

## Results

| Measure | Original | Inward | Best static shift |
| --- | ---: | ---: | ---: |
| Pixel differences | 0 | 0 | 0 |
| Sum of distinct destination cells | 56,290 | 56,290 | 56,290 |
| Destination visits, counting repeats | 69,970 | 69,970 | 69,970 |
| Row-span calls | 219,664 | 219,664 | 219,664 |
| Nominal rectangle cells | 81,376 | 73,042 | 81,484 |
| Normal-kernel pair iterations | 495,488 | 496,480 | 492,848 |
| Normal-kernel span cycle model | 16,141,648 | 16,162,912 | 16,088,784 |
| Change in normal span cycles | baseline | 0.132% slower | 0.328% faster |
| Additional asset/offset bytes | 0 | 333 | 427 |

Cell totals are sums over independent frame placements, not the number of
simultaneously allocated RAM tiles. Savings in RAM tiles are zero in every
case. Normal-kernel totals exclude flame frames, which use the separate
per-pixel underlay path in production. Tinted/protected spawn contexts also
need that path; no speedup for them is claimed.

The cycle model counts instructions in the current aligned/shifted AVR span
loops, including opaque, transparent and half-transparent pair branches.
It excludes C dispatch/setup, row lookups, admission, offset metadata reads,
coordinate correction, copying fresh backgrounds and special tint kernels.
This is an offline instruction model, not an emulator or whole-frame benchmark.
Frames and placements are uniformly weighted rather than sampled from gameplay.

Best static packing saves only 2.140 modeled span cycles per nonempty piece,
on average, before the additional metadata and coordinate work. Mount frames
save approximately 0.2..0.36% of span cycles. Sparse explosion and spawn-feet
frames improve more (2.77% and 2.28%) but remain small contributors.

## Why the RAM savings disappear

The current renderer already admits a destination quadrant only if that piece
has an opaque pixel there. Its bitmap counts the union of those cells, and
composition reuses previously allocated RAM tiles. Preserving every piece's
opaque pixels also preserves that piece's destination-cell set, so repeated
destination visits are invariant too. Only transparent byte-pair iterations
inside the surviving spans can change.

The proposed inward shifts do shrink the nominal rectangles. The example
14-pixel disc is independently exercised in `tests/piece_packing_tests.py` at
all 128 alignments/flips, with exactly the requested four shifts. Its nominal
rectangle footprint shrinks while its real RAM-cell footprint stays identical.

## Flash and integration limits

The storage comparison retains all existing native subset source indices,
deduplicates transformed cells and rows, and includes the existing 8-byte row
maps, 16-byte partitions, work/vertical bytes and row opacity dictionary.
Offset storage uses one packed signed XY byte per original source index
(277 bytes). This is one straightforward metadata layout, not a lower bound.
Pointer/alignment changes and new runtime code are excluded.

Original row dictionary: 397 rows. Inward: 403 rows and one extra unique tile.
Best static: 427 rows. The actual shared-row layout search finds legal byte-index
windows for both alternatives, and every bank stays below 64 unique tiles.
Nevertheless, shifting reduces existing row sharing and consumes extra flash.
Screen-edge clipping/wrapping, runtime offset decoding and special tint behavior
would still require implementation and verification before any ROM change.

Recommendation: keep the current layout. The measured work reduction is too
small to justify a general offset path, and it cannot provide additional RAM
tiles. More promising targets would reduce source pieces, row-span calls or
background-copy work; packing these same opaque pixels does none of those.

The reproducible JSON is
`default/native/piece-packing-comparison/result.json`, including per-frame and
per-category metrics and source hashes. The existing ROM hash remains
75819eb4c6d7e70b16f85c50a1de75596361ef5c76cdc33ac8570b89b762bfc7.
