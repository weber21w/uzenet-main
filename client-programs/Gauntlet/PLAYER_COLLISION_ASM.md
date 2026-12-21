# Player collision in assembly

PlayerObstruction now runs in `actor-probes.S`. The original C implementation
is retained in `tests/reference/player_obstruction.c` for differential checks.
The conversion is shared by normal and TAS builds; it adds no behavior flag
or TAS-specific exception.

The routine retains the original order and arithmetic:

- Reject signed Y coordinates outside 0..464 and mask X to nine bits.
- Traverse three ascending, wrapped object columns, preserving list order.
  Skip reserved slots, ghosts and kind 26 as before. Test overlap at the new
  position, then exclude actors already overlapping the player.
- Preserve solid/contact results and DiagonalTarget's signed-byte X selector
  and unsigned-word Y comparison. MovingX, ActorOverlap and DiagonalTarget
  remain the production helpers.
- Read each terrain footprint row through ReadWorldRow, retaining seam
  splitting, byte-sized corner clipping, interaction/kind read order,
  Walkover results and the original overwrite/tie rules.

Cached column heads, links and actor Y coordinates are addressed directly.
Kind bytes still come from SPI RAM. This removes cache-lookup call overhead;
it does not skip probes, lower limits or defer collision work. Walkover is
outlined as a shared C helper instead of duplicating its body. The renderer,
SPI protocol and interrupt settings are unchanged.

The assembly saves fourteen registers and uses three local bytes. C asserts
guard the SPI layout. Tests verify AVR return values, register preservation
and the zero register.

## Results

Normal BL5 firmware falls from 61,328 to **61,222 / 61,440 bytes**, recovering
106 bytes and leaving 218 free. Static SRAM remains 3,881 bytes, with the same
215-byte stack reserve. The single-file UZE remains 38,704,128 bytes with all
114 runtime assets. SHA-256:
`408bb4147511485b71a15775d26a8bba4076051a119b6a438f79770ed6097b15`.

- `tools/check_player_obstruction.py`: 375,296 AVR comparisons with retained
  C. Covers every Y word, every valid masked X/Y coordinate, all kind bytes,
  slots 0/1/2/63/64/65/126/127, diagonal selectors, already-overlapping actors,
  multiple actors per column, corner clipping and exact SPI/callback traces.
- `tools/check_player_obstruction_emulator.py`: 844 comparisons using actual
  SPI data and the production collision helpers. Includes 828 interrupt-free
  measurements and 16 calls with normal interrupts. Every measured call is
  faster: 108..716 cycles saved, averaging 305.62. Stack-guard prefixes improve
  from 152 to 161 untouched bytes in this fixture; this is not a whole-game
  stack bound. The complete SPI world remains unchanged by the calls.
- Three level-ten runs, 300 updates each: single-player walking, two-player
  walking, and two-player walking/shooting. All record zero missed frames.
  Every health, monster-movement and actor-work sample matches the previous
  build. Average measured update time improves by approximately 2,201, 2,206
  and 940 cycles respectively; these measurements include interrupt time.
- The tested collision fixture matches the final UZE after undoing its
  drawing-entry redirect and firmware CRC. All 114 bundled assets verify
  against their sources.

Reports and the previous firmware are in `build/player-obstruction/`.
Level-ten traces are in `build/monster-animation/obstruction-*`.
Every emulator run reuses `default/cuzebox.exe`. No full TAS replay or hardware
timing certification was performed for this equivalent conversion.

The uzenet.us publication is unchanged.

Follow-up: the default build rejects vertically distant candidates before
SPI kind/X reads. See COLLISION_CULL_ASM.md. The TAS build retains this
document's original read order; check_player_obstruction.py selects it.
