# Iteration 22 status

Focus: deterministic gameplay-state coverage for wave setup, spawn safety, egg lifecycle, bird-to-bird outcomes, and pterry defeat cleanup.

## Added tests

`tests/gameplay_tests.c` now covers:

- egg-wave setup and normal wave setup
- deterministic egg-wave placement invariants
- player/enemy spawn safety scan order
- dissolved, occupied, and same-platform invincible spawn rejection
- egg timer transition to hatching
- hatching transition to rider-on-shell
- rider-on-shell transition to standing rider and hunter spawn
- player-winning bird-to-bird joust conversion/scoring
- player-losing bird-to-bird joust death/life/event scheduling
- pterry defeat scoring and defeated visual cleanup

## Gameplay fix

`CandidateEggLocationIsValid()` previously compared the current egg candidate against itself while validating egg-wave placement. The original 6502 loop starts at slot `$0B` and stops when the post-decrement index reaches the current Y slot, so only already-placed eggs are checked.

The C loop now matches that shape by iterating `x = 0x0B` down to, but not including, the current candidate slot. This also restores the original allowance of up to five eggs on a platform while still enforcing at least five pixels of X spacing against the already-placed eggs on that same platform.

## Validation

Passed:

```sh
make clean && make test
make && ./joust7800_port
```

`make test` output:

```text
gameplay tests passed
```

`./joust7800_port` output:

```text
P0 state=04 x=46 y=A0 score=000000 lives=04
```
