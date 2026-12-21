# Display-only walking smoothing

The game remains on the original 50 Hz simulation clock. Movement cells,
attack deadlines, hitboxes, poses, sounds, AI and rollback snapshots are unchanged.
The original walk advances by an eight-source-pixel cell roughly every nine
simulation ticks. In the cropped view that produces jumps of five or six pixels.

`platform/walk_motion.inc` retains two fractional screen positions outside
BarbarianState. While a fighter is in walking states 4..23, its displayed
position approaches the current canonical position by 9/16 pixel per simulation
tick. That rate matches four source-cell advances over a full 38-tick walk cycle.
Rendering uses integer pixels, so a roughly 28-pixel-per-second walk cannot
produce 50 distinct pixel positions per second without artificial shimmer.
Existing pose art and animation timing remain intact.

Attacks, hits, idle, turning states, scene invalidation, large position changes,
and a backward simulation counter snap to the canonical position. Repeated
renders with no simulation progress do not advance walking. Catch-up uses elapsed
game ticks; it does not redefine movement speed. Frame-counter wrap is supported.
No presentation state is saved, hashed or replayed by UzeNet.

The filter trails the logical walking cell. The measured sample reached a maximum
seven-pixel difference between the latest game cell and displayed position,
including rendering delay. Attacks and reactions immediately clear the filter.
Collision coordinates always remain canonical. This preserves the rules but
changes walking presentation and the visual impression of range while walking.

## Actual AVR comparison

A 120-video-field test runs the published build 5 and the smoothed ROM with the
same starting cells and physical controller input. It reads the displayed front
buffer actor history after each field, rather than counting renderer calls.

| Measurement over two seconds | Build 5 | Smoothed |
| --- | ---: | ---: |
| Visible position changes | 11 | 52 |
| Position changes per second | 5.5 | 26 |
| Largest displayed step | 6 pixels | 2 pixels |
| Canonical start/end cell | 10 / 21 | 10 / 21 |

The separate ten-second mixed combat sample records 501 simulation updates in
600 fields (50.1 Hz), zero raster deadline misses, and zero music/effect FIFO
underruns. The 120-field cadence sample records 100 updates, at most two
consecutive idle fields and at most three updates in a catch-up burst. These are
native AVR emulator measurements, not physical hardware or browser timing.

Proofs are `build/walking-comparison.json`, `build/motion-{baseline,smooth}/results.json`,
and `build/startup-check/results.json`. The latter still passes 68 AVR fixtures,
including headbutt/decapitation art, gnome spawning and whole-frame head/gnome
pixel comparisons. `tests/check_walk_motion.py` exercises more than 17,000
immutable-state renders, both walking directions, independent players,
combat interruption, warps, rewinds, counter wrap and scene reset.

## Memory and initialization

The motion state costs ten internal SRAM bytes and no additional SPI memory.
The ending candidate uses 60,746 / 61,440 flash bytes and 3,560 / 4,096 static
SRAM bytes. Its stack watermark leaves 199 bytes untouched after 337 bytes of
stack use. SPI reservations are 116,738 / 131,072 bytes, including animation
programs and ending text; the walking filter itself still adds no SPI bytes.
The latest walking capture has 54 visible changes in two seconds and a maximum
two-pixel step. Startup timing shifts the first sampled simulation frame, so
the comparison checks canonical cells at 66 equal simulation frames instead of
requiring the first raster samples to describe the same simulation instant.

To fit the display code, `tools/prepare_sfa.py` reuses the existing round
initializer for startup, then applies differences derived from the original
startup assignments. The original source initializer remains the oracle.
`tests/check_startup_defaults.py` compares every state byte for 256 initial memory
patterns. The native gameplay and rollback tests also continue to pass.

## Direction changes and screen re-entry

Build 7 also remembers each player's walking mode and the global facing. A
forward/backward or mirrored-mode change clears accumulated visual lag. Without
this reset, a lagging sprite could continue moving toward its former destination
for several ticks after a reversal. A facing change resets both players before
flipping their art. The original attack, hit and turn-state snapping remains.

An off-screen fighter cannot reuse stale visible position history when it
returns. A scene reset or discontinuous game-frame counter also invalidates
walking-mode history, including when the reset frame is idle. Ordinary animation
phase changes and the brief idle phase at the end of a walk cycle preserve the
filter, so continuous walking does not acquire a new jump each cycle.

Four additional AVR fixtures check both players reversing, facing changes and
screen re-entry. They compare every game-state byte before and after rendering.
The scanout table and its repeated terminal row are checked through both buffer
banks. The foreground row-table update walks its addresses directly and copies
the final row; the raster assembly and pixel timing remain unchanged.
