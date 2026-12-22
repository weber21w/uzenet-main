# Iteration 180: prediction input in standalone AVR assembly

Local v1 development build 51, not published. Public build remains 50.

JoustPreview_Input now lives in tools/native_prediction_avr.S alongside the
prediction state-copy and ground-motion leaves. It preserves first-NMI fire
sampling, release/debounce rules, type-3 flap lift, grounded Y adjustment,
skid clearing, joy delay, right-button precedence, in-air steering, ground
turning, skid thresholds and byte-wrapped acceleration. It reads the original
lift tables from program memory. The trailing NMI sample remains in the step
wrapper, preserving the existing two-NMI ordering.

The routine touches only caller-provided temporary motion and uses caller-saved
registers. It has no private SRAM, software carry writes, sound calls or stack
frame. Portable C remains available for host tests and AVR reference builds.
Prediction policy, the authoritative game simulation and network protocol are
unchanged. Both peers need the same compatibility build.

Program: 60,158 bytes, saving 4 bytes versus build 50, with 1,282 application
flash bytes free. Fixed SRAM remains 2,288 bytes; 49 RAM tiles and exactly 240
stack bytes. This pass advances the assembly conversion with a small flash
saving; it does not add RAM tiles. The appended sample pack is unchanged.
All 47 kernel sources match the baseline; shared firmware is untouched.

The AVR reference fixture now covers input as well as copying and ground
motion, comparing all 19 temporary bytes and all 1,213 shared RAM bytes with
boundary canaries, r1 and software carry checks. Inputs include simultaneous
left/right, press/release combinations, all horizontal velocity byte values,
grounded/airborne motion, joy delays, existing skids and byte wrapping.
Isolated -Os cycle measurements are fixture timings, not whole-game speedups.

Results: default/native/iteration180-verification.json and
 default/native/prediction51/prediction-assembly-verification.json.
Matching ROM/ELF/HEX, budget/config/provenance are archived in
 default/native/iteration180-build51/. Hardware testing is not claimed.

All 41,984 real-AVR comparisons pass, including 32,768 input cases with zero
mismatches. The input fixture uses 19.1% fewer cycles than retained C. Sanitized
host checks pass: 65,523 exact movement comparisons, 11 conservative fallbacks,
256 queue cases and 260 delayed UART grants. All 13 video scenes have zero
source-pixel mismatches, sync failures or compositor overruns while maintaining
60 Hz video / 30 Hz composition. Peak stack is 185 bytes, with 55 untouched.

Paired actual-ROM validation passes 105 matching game states, late join,
solo wave-1 restart, both-seat re-entry/quit, mixed audio and 48-byte stack
guards. All 216 applied prediction checkpoints preserve shared RAM/carry.
