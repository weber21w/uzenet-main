# Iteration 14 Status

Focus: exact `ReturnRandInA` ROM page and carry behavior.

## Added / changed

- Replaced the synthetic `RandB0PageProxy` with exact bytes for ROM page `$B000-$B0FF`.
- Renamed the table to `RandB0Page`.
- Updated `ReturnRandInA` to perform four 6502-style `ADC ($68),Y` additions with carry propagation.
- Added `ReturnRandInAWithCarry(carry_in)` for call sites where the original carry into the random routine is known.
- Preserved the final carry from the random routine in a small CPU carry shadow, so consecutive random calls can use the previous final ADC carry.
- Updated known-carry call sites:
  - `SpawnNewBird`: random turn timer seed is called with carry clear.
  - `SetBirdRandomTurnTimers`: carry into the random routine comes from the preceding direction `ADC #$01` approximation.
  - `CalculateLevelDifficultyRandomTimer`: carry comes from the third `ASL` of the level term, matching the original timer routine.

## Notes

The original routine is unusually carry-sensitive. It does not clear carry before summing bytes from `$B0xx`; the incoming CPU carry survives through `TYA/PHA/INC/LDA/STA/LDY` and affects the first `ADC ($68),Y`. This iteration models that explicitly where the C port can know the carry source.

The full project still is not 1:1 complete. Remaining exactness gaps include more CPU-flag-sensitive call sites, audio timing, visual DL hardware behavior, and some display-side paths that are currently RAM shims.

## Build check

```sh
make clean && make
./joust7800_port
```

Expected smoke-test output:

```text
P0 state=04 x=46 y=A0 score=000000 lives=04
```
