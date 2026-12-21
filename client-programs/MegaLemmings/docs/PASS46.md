# Pass 46 - optional per-level timers

Pass 46 adds a real optional countdown without changing current-Lix solo
semantics. UZLP v15 grows the directory entry from 256 to 258 bytes; the final
two bytes are a little-endian time limit in seconds. `0` means unlimited. All
469 bundled current-Lix solo levels remain unlimited, while hidden multiplayer
`Invertislands` now uses its authored 60-second limit.

The timer costs **no additional persistent AVR SRAM**. During gameplay the
selector-only `titleScrollClock` stores the timed flag and remaining seconds,
and unused high bits of the existing `physicsPhase` byte store the 0..14
subsecond simulation ticks. Countdown time advances on deterministic 15 Hz
physics ticks, so pause freezes it and the existing 4x mode advances it at 4x.
At zero, solo play succeeds if the required rescue count has been met and fails
otherwise; link play resolves immediately from the two rescue scores.

Timed gameplay replaces the lower-right `L###` HUD field with `MM:SS`; untimed
levels retain the existing level-number display. The added colon costs one HUD
tile (64 flash bytes). The solo selector cache is now 469 x 258 = 121,002 bytes,
still below its 128,000-byte two-bank envelope by 6,998 bytes. Gameplay remains
fully resident with zero SD access.

