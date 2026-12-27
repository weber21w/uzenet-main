# Astrostack AI optimization pass

This pass optimizes both AI execution time and default-build SRAM use without
changing the default level-6 search depth or evaluation weights.

## Speed changes

- Replaced repeated whole-well gravity scans with `AICompactWell()`, a stable
  single-pass bottom-up column compactor.
  - The old settle loop examined 66 cells per pass and could require multiple
    passes.
  - The new path reads each of the 72 visible well cells once per settle.
  - A deterministic validator compares the old and new algorithms on 10,000
    randomized wells.
- Both placement settling and scoring-chain settling now use the same compact
  gravity routine.
- Removed signed modulo/division wrap tests from the hypothetical placement hot
  path. Rotation/column wall checks already guarantee the four orbital offsets
  cannot wrap.
- First-ply simulation now reuses `AIApplyAndSettle()` instead of carrying a
  second copy of placement, legality, and gravity code.
- Converted live-well copying and danger counting to linear pointer scans.

## Size and SRAM changes

- Reduced `MAX_AIS` from 2 to 1. Astrostack currently exposes one CPU opponent
  controlling player 2; no shipped mode activates two AIs.
- Removed the unused `stuck_count` field.
- Removed unused AI state constants and the unused `ai_base_weights` table.
- Removed dead AI gravity and debug-render functions.
- Removed the unused third argument from `AISimulateMove()`.
- Source-layout estimate for the default build: AI state drops from two
  142-byte instances to one 141-byte instance, saving about 143 bytes of SRAM
  on AVR. Confirm the exact number with `avr-size` after the real build.

## Correctness cleanup

- Blocked-path fallback now scans `best_n` valid candidates rather than all four
  slots, avoiding reads of uninitialized candidate entries when fewer than four
  legal moves exist.

## Validation

Run:

```sh
cd default
make validate
```

The AI validator checks the one-opponent allocation, removal of legacy paths,
and 10,000 randomized gravity-equivalence cases. Host syntax checks passed for
all four combinations of audio on/off and experimental netplay on/off.

A real AVR compile and cycle measurement still require the Uzebox toolchain.
