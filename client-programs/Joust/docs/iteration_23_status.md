# Iteration 23 status

Focus: hard bird-to-bird vertical bounce exactness.

## Changed

- Fixed `VerticalBirdBounce()` in `src/collision_score.c`.
- The original 6502 code sign-extends the high Y velocity with `LDA hi / ROL / ROR hi / ROR lo`.
- The C port had accidentally rotated object X's high byte twice before rotating its low byte.
- That only shows up on hard vertical overlaps and specific velocity/carry combinations, so it was easy to miss without a targeted test.

## Tests

- Added `TestBirdVerticalBounceExactShift()`.
- The test sets up two airborne enemy birds with a high Y-overlap collision and velocity values that expose the extra-rotate bug.
- `make test` passes.

## Still incomplete

- This does not change the remaining platform/audio/video stubs.
- More collision tests are still useful, especially player-vs-player gladiator/team popup placement and troll-grab/death edge cases.
