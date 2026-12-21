# Treasure-results health awards in assembly

Default builds implement `PlayerResults` in `results-award.S`. TAS and
password-enabled builds retain the original C, including password generation.
This converts a screen-update routine; no gameplay scheduling, rendering,
audio, networking, or SPI timing code changes.

The routine saves three registers instead of six and keeps the player mask
directly, avoiding a separate loop index and mask. Player context swaps and
health-limit calls retain their original order. Counts zero, one and two are
supported, matching the game's player-count domain.

With pending bits zero, only escaped players receive their character/rank
maximum health. With pending bits set, the high byte of the wrapped 16-bit
health-minus-cap result decides whether an award remains. A player who has
not exited remains pending without receiving health. Escaped players gain
one point, including the original 65535-to-zero wrap, which clears their bit.
Other pending bits are ignored. Both player contexts are restored afterward.

## Measurements

- `PlayerResults`: **152 -> 124 bytes**, saving **28 flash bytes**.
- Flash: **61,096 / 61,440 bytes**, leaving **344 free**.
- Static SRAM: **3,899 bytes**, unchanged; 197 bytes gross stack space.
- Twenty-eight isolated emulator calls save **26-46 cycles** each. Normal
  two-player count-up saves 46 cycles; immediate refill saves 26.
- Minimum sampled untouched stack guard increases from **177 to 180 bytes**.

## Verification

135,152 AVR comparisons against the original C cover every 16-bit health
value, every pending byte, all character/rank cap boundaries, mixed exit
states, zero/one/two players, return masks, health wrap and ordered calls.

Twenty-eight real calls use the actual `HealthLimit` and full `PlayerSwap`
implementations. Cases include every character at ranks zero and eight,
single-player and mixed-player awards, immediate refill, timeout, individual
pending bits, wrap, difference 255/256, unused pending bits and clamped ranks.
Both health values, complete serialized state, cache and full SPI hashes match
the preceding firmware. Callee-saved registers, stack, r1 and interrupt-enable
checks pass.

Protected TAS input sections, now including `PlayerResults`, remain byte-identical.
The password-enabled default C section also remains byte-identical, and all
three TAS/password combinations suppress the assembly definition.

Verification is deliberately focused on this results-screen routine. Neither
the gameplay benchmark nor the full TAS movie was rerun, and no new frame-miss
claim is made. The UZE still includes all nine assets, including PAUSE.DAT.
This is a local build; public development build 3 remains unchanged.

Evidence: `build/results-award-asm/summary.json`.
