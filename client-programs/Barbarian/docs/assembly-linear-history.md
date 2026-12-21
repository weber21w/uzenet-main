# Linear scanout and compact old-pose repairs (local)

The scanout now calculates successive row addresses in registers instead of
reading a 387-byte SRAM table rebuilt by C at every presentation. A latched
buffer base and camera retain the original three-row HUD anchor. The signed
camera correction occurs immediately after the last HUD row. Both paths have
the same cycle cost; moving the kernel pointer to a register pair preserves
the previous SPI and pixel timing exactly.

`Present`, actor history/palette preparation, bounded pose loading, blade
cursor initialization and the retained-front comparison now use AVR assembly.
The original game rules in `Barbarian.c` remain unchanged. Palette preparation
temporarily uses the existing ten-byte pose-cache tail before `BladeBegin`
initializes its two cursors there.

Two buffers each retain 80 one-byte source-row bounds for both fighters.
Four-pixel outward quantization covers every old sprite and blade pixel.
On a pose or vertical change, the old bounds replace the broad old-canvas
repair; unchanged pose/y still uses the preceding exact-header fast path.
Removed fighters, facing changes, clipping and the existing wound-band
repair are covered. The head and gnome keep their previous repair path.
Bounds are committed after drawing, so vertical motion cannot overwrite a
source row that is still needed later in the same frame. Translation,
palette and facing changes reuse their source bounds without rebuilding them.

The independent bound matrix uses 77,468 repair bytes versus 111,326 with
the previous canvas rectangles, about 30.4% less. That matrix is a correctness
and transfer-volume check, not a whole-game speed measurement.

The 66-byte pair-table builder occupies the unreachable end of the existing
auxiliary-next ADPCM lookup plane, after the CRC routine. The signed clipping
leaf fills the existing pre-mixer alignment gap. All valid decoder bytes and
state transitions remain unchanged. No SPI allocation or clock changes occur.

Matched 48-evaluation native traces after two warmups, stopping at the verified
render return. Composition means exclude cached buffer swaps and include
interrupts, audio servicing and raster waits:

| Workload | Previous mean | Current mean | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: |
| Moving fighters | 20.318 ms | 20.135 ms | 27.737 ms | 4 / 26 |
| Sword wound | 17.354 ms | 17.056 ms | 30.173 ms | 19 / 48 |
| Living fighters with camera offsets | 19.838 ms | 19.776 ms | 27.654 ms | 3 / 26 |
| Controlled pose changes | 27.045 ms | 25.159 ms | 31.590 ms | 38 / 48 |

Pose changes improve about 7.0%, but **20 ms on every changed frame is not
achieved**. The wound maximum increases in this trace. Raster phase and audio
service affect individual calls; improving the average is not a deadline
guarantee. A fresh instruction profile puts most remaining work in assembly
scanout, composition, row preparation, SPI transfers and sound. Further C
replacement alone is not sufficient evidence of a 50 Hz renderer.

Flash uses 61,438 / 61,440 bytes. Static SRAM uses 3,559 / 4,096 bytes, 62 fewer
than the preceding build after adding the 322-byte bound cache/validity flags.
SPI reservations remain 130,928 / 131,072 bytes, with 144 free across gaps.
The full native run leaves 217 stack bytes untouched (320 observed stack bytes).
Packed assets, sounds and music are unchanged. Public build 19 is unchanged.

Validation includes 56 cycle-exact scanout comparisons (all 28 cameras, both
buffers), 1,146,880 viewport pixels, 2,400 actor-preparation cases, 760 bound
commits, 38,912 cached-bound repair calls, 56 presentation cases, 380 blade
initializations, 2,400 retained-frame decisions, the independent compositor
suite, linked pause/snapshot/mixer checks, 113 native gameplay/render fixtures and two-console
shared Back/Quit. Exact-ROM results and source fingerprints are collected in
`build/asm-bounds-summary.json` by `tools/summarize_history_bounds.py`.
Physical hardware and a whole-match frame-time guarantee remain unverified.
