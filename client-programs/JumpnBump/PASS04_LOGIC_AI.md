> **Pass 05 correction:** the pass-04 experiment that reduced link mode to two
> player records and 24 RAM tiles / 16 sprites was invalid and has been reverted.
> Current builds retain four rabbits and 39 RAM tiles / 23 sprites. See
> `PASS05_FOUR_RABBIT_LINK_FIX.md`.

# Recovery pass 04 - 16-bit physics, network trimming, smarter bots

Pass 04 is a size/performance pass over recovery pass 03. It does not expand the
wire protocol. The one-byte adaptive link format is unchanged.

## Hot game-logic changes

- Player x/y position and velocity are now signed Q10.6 (`s16`) instead of
  signed 16.16 (`s32`). The 352x272 world fits comfortably in Q10.6's roughly
  -512..+512 pixel range and retains 1/64-pixel subpixel resolution.
- Run acceleration, braking, ice acceleration, normal gravity and water jump are
  represented exactly at the new scale. Ground jump and stomp bounce differ by
  less than 1/64 pixel/frame from the old constants. Water gravity alternates
  one/two Q10.6 units, preserving the old 1.5-unit mean exactly.
- Ground and ice state now come from the downward collision probes already
  needed by `move_vertical()`. The old extra ground probes in physics, AI and
  animation are gone.
- The downward probe checks the first pixel below the 16x16 body. This prevents
  fractional gravity from making the internal grounded state flicker while a
  rabbit is standing on a platform.
- `pad` and `last_pad` are `u8`; Jump'n Bump gameplay uses only Left/Right/Up.
- The animation frame counter is `u8`; only its low animation phase bits are
  used.

## Link-build trimming (current pass-05 state)

The valid link-core trimming remains: u8 input values, u8 simulation/capture
counters, `repair_word==0` as the no-repair sentinel, skipped rendering when a
network field does not advance simulation, and local-role camera following.

The attempted two-player simulation and reduced Mode-3 compositor budget have
been removed. Link builds now retain all four player records, all four rabbit
metasprites, 39 RAM tiles, and 23 sprite descriptors. P0/P1 are linked humans;
P2/P3 are deterministic bots.

Four Q10.6 player records use roughly 68 bytes versus roughly 108 bytes for the
old four-player 16.16 records, so the physics conversion still saves about 40
bytes of player state while preserving the complete game.

The AVR link still enables linker relaxation (`--relax`).

## Bot AI

The bots remain intentionally cheap; there is no flood fill or pathfinding.
They now:

- lead moving targets by about eight frames;
- evade horizontally when a falling opponent is in likely stomp range;
- jump walls;
- jump an open ledge when the target is level/above, but deliberately run off
  the ledge when the target is below;
- jump toward nearby higher opponents;
- make deterministic offensive hops at same-level opponents in useful range.

The old random jump was removed. Bot behavior therefore no longer consumes the
spawn RNG stream.

A deterministic 20,000-frame host tournament with P0 idle produced 29 bot
stomps in pass 04 versus 10 with pass 03's bot routine. This is only an
aggression sanity check, not a claim that kill count alone measures AI quality.

## Validation

`make host-test` passes:

- ordinary four-player gameplay/renderer smoke test;
- stable grounded-state/no-sinking regression;
- bot stomp-evasion regression;
- bot offensive-hop regression;
- tiny-link role 0 and role 1 tests;
- delayed-peer adaptive lag growth and stable lag recovery;
- duplicate implicit repair;
- invalid-byte rejection;
- 300-frame link run crossing the u8 255->0 counter wrap;
- asset bounds/budgets;
- optimization-shape checks.

ASan/UBSan host builds also pass for gameplay and link tests.

`avr-gcc` is still unavailable in the assistant environment, so the actual AVR
Program/Data numbers and physical two-console timing remain the next hardware
check.
