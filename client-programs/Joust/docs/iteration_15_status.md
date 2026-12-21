# Iteration 15 Status

Focus: CPU carry/flag-sensitive timer and AI-random paths.

## Added / changed

- Added a small exported CPU carry helper layer:
  - `Cpu_GetCarry()`
  - `Cpu_SetCarry()`
  - `Cpu_ADC()`
  - `Cpu_SBC()`
  - `Cpu_ROL()`
- Corrected `CalculateLevelDifficultyRandomTimer()` so the final carry from `ReturnRandInA()` feeds into the first `ADC #RandomTimerLoopAddend`, and every difficulty-loop `ADC` chains its carry into the next loop iteration.
- Corrected `UpdatePterryRespawnTimer()` so it uses the original `ROL Temp5E` / `ROL Temp5F` sequence, including the incoming carry from the timer routine and the outgoing carry into `ADC #$80` / `ADC #$00`.
- Corrected `SetBirdRandomTurnTimers()` so the low-byte carry from `ADC TurnCheckTimerValuesLoLUT,Y` is not propagated into `TurnCheckTimerValuesHiLUT,Y`; the original routine loads/stores the high byte directly.
- Preserved the post-low-byte-ADC carry in the CPU carry shadow for routines that return with carry still meaningful.

## Notes

The main fixes here are not cosmetic. The 6502 routine relies on flags surviving across instruction sequences where C code would normally throw that state away. This affects pterodactyl respawn timing, egg hatch timers, and AI bird turn timers.

The full project still is not 1:1 complete. Remaining exactness gaps include more CPU flag edge cases, display-side event routines, audio timing, and real MARIA/HSC hardware behavior.

## Build check

```sh
make clean && make
./joust7800_port
```

Expected smoke-test output:

```text
P0 state=04 x=46 y=A0 score=000000 lives=04
```
