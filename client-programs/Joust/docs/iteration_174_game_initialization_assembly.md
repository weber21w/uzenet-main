# Iteration 174: game initialization and ending delay assembly

Local v1 development build 45. Public build 44 is unchanged.

`tools/native_game_init_avr.S` replaces `ColdInit`, `InitializeNewGame`,
`InitPlayerLivesAndBonus` and the native, HSC-disabled `ProcessGameEndingDelay`.
The original C remains for desktop/reference use. The kernel, renderer, audio,
network protocol and shared firmware are unchanged by this pass.

The two initial new-game clear spans are adjacent: 36 ES bytes followed by
37 object bytes. A single 73-byte clear gives the same state before the first
callback. The builder checks the complete compact span and original adjacency.
Cold start clears exactly all 1,213 game bytes. Both use a shared zero loop
with an 8-bit byte counter and a block counter, reducing ordinary iterations
from six cycles to five. Callers supply the byte remainder and ceil(length/256).

Grouped constant stores use AVR's short Z-displacement form where offsets fit.
The bird setup loop holds its original player index across callbacks, reads
demo mode again for each bird, and overwrites only the fields the C overwrites
after spawning. The game-over delay preserves byte wrap, high-bit reload,
callback order and its boolean result. Emulated carry is reset only by cold
start; callbacks retain control of later carry changes.

## Independent comparison

The fixture extracts the exact retained C bodies and compares final RAM, carry,
return values, callback sequence/arguments and callback-entry RAM hashes.
Callbacks mutate player count, demo mode, object state/coordinates, lives,
timers and carry, and clobber AVR call-clobbered registers. Four-byte canaries
on both sides of game RAM are checked after both implementations.

8,448 cases pass with zero mismatches:

- 1,024 lives/bonus cases include every byte-valued player count.
- 4,096 ending-delay cases include every game-active byte, timer boundaries,
  callback mutation and early/expired return paths.
- 2,048 new-game cases cover both player counts and every demo byte, including
  callbacks changing count/mode after initial reads.
- 128 cold-start cases compare full zeroing, presets and callback state.
- 1,024 new-game and 128 cold-start cases use minimal callbacks to isolate
  initialization cost from the full-RAM trace instrumentation.

The minimal-callback measurements use 7.0% fewer cycles for new-game setup
(689,664 versus 741,382) and 15.9% fewer for cold start (805,888 versus 958,208).
These are isolated routine measurements, not whole-game speedups. The tiny
lives helper is one cycle slower on average than its C fixture, while the
ending fixture adds about four cycles per call; C inlining benefits those
small comparisons. Complete initialization measurements include helper costs.

## Final budget and verification

Program: 57,198 / 61,440 bytes, saving 134 bytes from build 44; 4,242 free.
Fixed SRAM remains 2,286 bytes, with 49 RAM tiles and 242 stack bytes against
the 240-byte reserve. No new RAM tile is claimed. The UZE remains 185,756 bytes
with the same appended 123,804-byte sample pack.

All 13 source-pixel/video scenes pass 60 Hz cadence, sync, compositor deadlines
and stack checks. Actual-ROM sample and synthesized startup/playback checks
pass. Paired ROMs exercise late join, solo restart, both-seat re-entry, quit,
authenticated score submission and mixed audio backends with matching states.

All 47 kernel files remain byte-identical. No hardware test or publication is
included. Exact results are in `default/native/iteration174-verification.json`;
the verified ROM/ELF/HEX are in `default/native/iteration174-build45`.

Published build 45: https://uzenet.us/api/roms/22/download. Public download SHA-256 matches the tested ROM; build 44 remains in release history. Version remains v1 development. Online score firmware/browser/server rollout remains pending.
