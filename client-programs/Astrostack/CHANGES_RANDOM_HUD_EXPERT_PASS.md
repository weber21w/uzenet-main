# Astrostack random/HUD/Expert pass

## Piece generation and pre-round entropy

- Replaced the old fixed 128-entry spawn sequence with a uniform four-entry
  color set: RED, GREEN, BLUE, and STAR.
- Piece selection now uses two PRNG bits, so both wells can receive every
  playable color and RED is no longer excluded by the old sequence behavior.
- Added a frame-updated pre-round seed. The kernel PRNG advances once per
  VSync while the title screen, submenus, and READY state are waiting for
  player input.
- Added a nonzero fallback seed so an unavailable/zero true-random seed cannot
  leave the LFSR locked at zero.
- The round seed is locked only when READY is accepted. Both players are then
  primed from the same seed, preserving identical piece order in versus play.
- Both the active opening pair and the preview pair are primed at READY, so the
  CPU evaluates the actual opening piece during the countdown.

## 32-tile Mode 3 layout

- Enabled Mode 3 extended horizontal resolution with a 32-tile VRAM stride.
- Recentered the two well frames symmetrically:
  - one tile outside the left frame,
  - two tiles between the frames,
  - one tile outside the right frame.
- Recentered title/menu elements and previews for the wider display.
- Changed inactive-sprite hiding to use an offscreen Y coordinate; X=256 wraps
  in the eight-bit sprite coordinate field used by this mode.

## Border-backed match counters

- Added dedicated lower-half digit tiles composited over the straight top-well
  rail, eliminating the black/incorrect background under the large counters.
- Shifted the left counter away from the corner and mirrored the right counter.
- Reused duplicate composite shapes, reducing the required HUD set from 20 to
  16 tiles.
- Added compile-time and static checks that the complete Mode 3 tile table uses
  exactly indices 0 through 255.

## Expert AI

- Expert now performs exhaustive two-ply refinement across every legal
  first-piece placement on normal boards instead of refining only the top four.
- In immediate danger it retains the top-eight emergency beam so a move is
  selected before a short high-stack drop can lock.
- Fixed hypothetical evaluation so the already drawn live pair is removed
  before simulating that same pair at a candidate position.
- First-ply search now consumes the full per-frame AI budget rather than only
  one candidate per frame.
- Expert receives eight simulations per countdown frame and four per active
  gameplay frame. Easy, Normal, and Hard retain their deliberately reduced
  choice quality and movement speed.
- The exhaustive first-ply index is read directly from the existing score
  array, avoiding a 24-byte SRAM candidate list.

## Estimated memory effect

Relative to the previous pass:

- 32-tile VRAM: approximately +52 bytes SRAM.
- PRNG state and larger compact AI candidate list: approximately +8 bytes SRAM.
- Total expected SRAM increase: approximately 60 bytes.
- Border-backed digit graphics add 1024 bytes of flash, partly offset by
  removing the old 128-byte spawn table.

The exact result must be taken from the real AVR linker and `avr-size` output.
Based on the previous 3671-byte data result, the expected data use is roughly
3731 bytes (about 91.1%), leaving roughly 365 bytes before linker variation.

## Validation

`make validate` now checks:

- 32x26 display bounds and symmetric well coordinates,
- uniform four-color spawning and nonzero frame-shuffled seed handling,
- shared active/preview opening sequence,
- complete 0..255 tile-index budget,
- border-backed digit assets and maps,
- safe sprite hiding in 256-pixel mode,
- exhaustive Expert refinement and complete AI tick-budget use,
- 10,000 randomized old/new AI gravity-equivalence trials.

Host C syntax checks also pass with audio and netplay independently enabled and
disabled. A real AVR build is still required for exact flash/SRAM totals and
cycle behavior.
