# Standalone input policy, local build 65

`tools/native_uzebox_input_avr.S` implements `UzeboxInput_MapRawTo7800`
and `UzeboxInput_ReadAndApply`. The mapper packs the two direction nibbles,
inverts their active-high game bits to Atari active-low switches, maps either
flap button, and retains console START/SELECT/RESET behavior. A null pointer
returns neutral input. The four-byte struct return follows the AVR ABI.

The input-update entry calls the existing raw reader, accumulates newly pressed
buttons independently for both players, then shares the mapper's register entry.
It publishes the four mapped bytes directly to `joust_native_input`, matching
`Platform_SetInput` without materializing a temporary stack structure. Only
caller-clobbered registers are used; r1 remains zero. No permanent SRAM is added.
The portable C versions remain available outside native AVR builds.

The actual AVR comparison fixture exercises every 16-bit word on each player
separately, followed by 65,536 mixed-player pairs. All 196,609 mapper comparisons
(including null) and 196,608 read/apply comparisons pass. Cases include every
RESET/high-bit combination and varying previous/accumulated button state.
Measured non-null mapper corpus totals are 10,223,616 assembly cycles versus
13,467,648 portable C cycles (24.1% fewer). Worst measured calls are 52 versus
70 cycles, including the measurement fixture's call/result/marker overhead.
These are helper measurements, not whole-frame percentages.

Program is 61,230 bytes, 54 fewer than build 64, leaving 210 application bytes.
Fixed SRAM including alignment stays 2,282 bytes; 49 RAM tiles and 246 bytes
available stack remain, with a 240-byte requirement. The UZE remains 187,904
bytes. Appended audio and all four SD-score sectors retain their layout.
Kernel, firmware, input layout and network packet format are unchanged this
iteration. Development compatibility build is 65; public UzeNet remains 59.

Final test evidence is archived with `default/native/iteration194-build65`
and `default/native/iteration194-verification.json`. Physical hardware has
not been tested.

The 15-scene sample-audio renderer suite covers 6,020 video fields at 60 Hz,
with zero source-pixel mismatches, sync errors, compositor overruns, cadence
misses, admission-count mismatches or retained-image errors. Minimum measured
untouched stack guard is 58 bytes. Actual-ROM SD-score tests pass both-seat
initials, all eight dismissal buttons, ranking, difficulty isolation and reset
persistence, retaining the 48-byte watched guard. Program/audio and neighboring
score sectors remain unchanged by saves.

Paired actual-ROM testing completes with 163 matching states (203 steps per
console), late join at step 40, host progress preserved and a 59-field transfer.
Both seats exercise BACK/QUIT and re-entry; solo game over resets to wave 1.
Prediction leaves shared gameplay state unchanged. Sample and synth backends
run together, with zero UART errors, at most two cycles of line deviation,
and the 48-byte watched stack guard retained.
