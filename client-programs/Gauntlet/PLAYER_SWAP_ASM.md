# Faster full player-context exchange

PlayerSwap exchanges the active gameplay globals with the stored second
player context so the same movement, collision and combat routines can run
for either player. The context is 33 bytes: position, health, inventory,
camera, movement and combat/status fields. It is an internal SRAM exchange,
not a network transfer. PlayerRenderSwap remains the separate, smaller
renderer-only exchange.

The prior implementation was already inline assembly in `monsters.c`.
The optimized routine and table now live in `actor-probes.S`, near the
gameplay callers. The previous implementation is retained verbatim in
`tests/reference/player_swap_inline.c` for comparison.

The new pointer table tags word entries with bit15, which is spare for
AVR SRAM addresses. Unrolled word handling removes the per-byte loop and
per-field width comparison. Player X/Y and attack/invulnerability are
adjacent bytes and become word entries, reducing the table from 26 to
24 entries. The same 33 bytes are exchanged in the same order. C asserts
guard every other-context field offset; linker assertions guard both
adjacent global pairs. A negative link test confirms both checks reject
incorrect assumptions. The tag is cleared before accessing SRAM.

Both versions save only Y, leave r1 zero, keep interrupts enabled and use
the same context layout. No gameplay rules, limits, TAS exceptions, snapshot
fields, renderer behavior or networking protocol change. An active-player
pointer design has not been benchmarked; it would remove copies while
changing addressing throughout the game, so this result does not establish
which complete architecture is faster.

## Results

Normal BL5 flash falls from 60,830 to **60,828 / 61,440 bytes**, leaving
**612 free**. The pointer table saves four bytes; linked layout accounts
for the two-byte total reduction. Static SRAM remains **3,881 bytes**,
with the same 215-byte stack reserve. The UZE remains 38,704,128 bytes
with all 114 runtime assets verified. SHA-256:
`6e866b89578b29c4378385ccd69d27682edee20bc58707927110e000d3b8fe85`.

- `tools/check_player_swap.py`: **65,536 AVR contexts** checked against both
  the retained prior assembly and an independent expected-byte oracle.
  Both complete contexts and their guards match; a second swap restores
  the original bytes.
- `tools/check_player_swap_emulator.py`: **272 production comparisons**,
  including all byte patterns across the actual scattered globals and
  second context. All **256 ISR-free calls fall from 717 to 568 cycles**,
  saving **149 cycles (20.8%)**. Sixteen additional calls retain interrupts.
  SP, r1 and callee-saved registers pass. Unrelated globals remain unchanged
  in ISR-free calls; the complete 128 KiB SPI image is unchanged. The
  minimum untouched stack guard remains 205 bytes in this isolated fixture,
  which is not a whole-game stack bound. Only the fixture redirects drawing
  and chains returns to avoid running gameplay between arbitrary contexts.
- **Level 9**, two players walking/shooting, 300 updates: missed frames
  improve from **66 to 64**. Every one of the 52 serialized gameplay fields
  plus actor/NES/projectile hashes matches on every update, along with six
  full SPI snapshots. Average measured update time falls from 188,097.61
  to **184,736.27 cycles**; maximum falls from 528,125 to **526,418**.
  These are elapsed measurements including interrupts and frame boundaries.

Reports and previous firmware are in `build/player-swap/`; gameplay traces
are in `build/monster-animation/player-swap-level9-{before,after}/`. The
tested fixture matches the final UZE after undoing its drawing-entry jump
and firmware CRC. Every emulator run reuses `default/cuzebox.exe`. No full
TAS replay or hardware timing certification was performed for this
equivalent optimization. The uzenet.us publication is unchanged.
