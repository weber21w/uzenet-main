# Iteration 21 status - deterministic gameplay tests

This iteration adds a small regression harness so future 1:1 gameplay fixes have something concrete to protect.

## Added

- `tests/gameplay_tests.c`
- `make test` target in the Makefile
- reusable gameplay snapshot capture for RAM-side state checks

## Current tests

- Neutral startup snapshot after 16 frames:
  - P0 normal state
  - starting X/Y position
  - zero score
  - 4 lives
  - level BCD 1
  - timer advancement
- `ReturnRandInA` deterministic sequence:
  - first 8 values from extracted `$B000-$B0FF` page
  - carry after each call
  - seed increment after each call
- Normal-game NMI fire latch behavior:
  - press edge is visible immediately
  - release edge updates `LastFire` first
  - `CurrentFire` release catches up on the next sample
- Player skid edge cases from iteration 20:
  - pressing right while already left-skidding does not cancel or alter velocity
  - pressing left while already right-skidding does not cancel or alter velocity
- BCD score/bonus boundary:
  - `007950 + 000050 = 008000`
  - bonus life is awarded when the extra-life threshold rolls over

## Build/test

```sh
make clean && make && make test
```

Expected test output:

```text
gameplay tests passed
```

## Notes

This is not a substitute for an original-ROM trace comparison. It is a low-friction guardrail for the translated C code. The next useful step is to keep adding tests around every exactness fix: wave setup, spawn safety, egg lifecycle, bird-to-bird joust outcomes, and pterry charge/death outcomes.
