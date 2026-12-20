# Iteration 34 — compact optional CPU opponent

## Build profiles

The default build remains the established two-player target with
`POOL_CPU_PLAYER=0`.

- `make cpu-safe`: CPU enabled, 8 RAM tiles, 20 sprites, audio disabled.
- `make cpu`: CPU enabled, 16 RAM tiles, 24 sprites, inline audio enabled.

CPU support is optional because the ATmega644 flash budget is already tight.
Directional Clang-AVR application-object comparison measured about 3,041 bytes
of additional flash-like content and three bytes of static state. Check the
real AVR-GCC `avr-size` result after linking.

## Shot selection

The CPU is player two. For each turn it:

1. Determines the legal target kind from the open table or assigned group.
2. Evaluates each legal object ball against all six pocket centres.
3. Computes the ghost cue-ball centre required to send the object ball toward
   the pocket.
4. Scores cue travel, object travel, cut severity, and sampled lane blockage.
5. Selects shot power from the resulting path length.
6. Calls the chosen pocket for a legal 8-ball attempt.

If the CPU receives ball in hand, it searches a coarse deterministic placement
grid and immediately enters its visible planning state. CPU aiming remains on
screen for 36 frames before the cue impulse is applied.

## Deliberate limits

There is no copied physics state and no candidate trajectory simulation. The
CPU does not currently search banks, combinations, kicks, safeties beyond a
blocked-lane fallback, English, cue elevation, jumps, or masse shots. This keeps
both SRAM and flash impact bounded.

## Validation

`tools/test_iter34_cpu.c` verifies legal-group filtering, refusal to target the
8-ball early, ghost-shot planning, called-pocket selection, think-state timing,
and automatic ball-in-hand placement. Both CPU-disabled and CPU-enabled source
configurations are compiled with warnings treated as errors by
`tools/run_host_tests.sh`.
