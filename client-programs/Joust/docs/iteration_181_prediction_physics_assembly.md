# Iteration 181: prediction physics in standalone AVR assembly

Local v1 development build 52, not published. Public build remains 50.
Build 51's input conversion is fully verified and archived separately.

JoustPreview_Advance moves the temporary-motion physics integration into
 tools/native_prediction_avr.S. It reads the current type-3 compact RAM speed
limits, applies the original unsigned/signed clamping order, and rejects LUT
indices above 10 before any motion write. It integrates fractional X, wraps
only the high byte at the existing boundaries, reads original flash increments
and weight, applies gravity only while airborne, and clamps vertical speed.
The ceiling rebound negates the two velocity bytes independently before its
two shifts, retaining the original 6502 arithmetic. A troll-height crossing
returns false, preserving the renderer's last-safe-pose behavior. No enemy,
combat, score, sound or shared-world outcome is predicted.

This is a leaf routine using caller-saved registers, with no private SRAM,
stack frame, mutable game scratch or software-carry writes. Retained C remains
available for host and independent AVR comparisons. The test fixture uses the
existing C physics helpers, including gravity and rebound, rather than a
second hand-written math oracle. The step wrapper retains platform collision,
ground animation and trailing-NMI ordering.

Program: 60,142 bytes, saving 16 bytes versus build 51 and 20 versus published
build 50. Application flash free: 1,298 bytes. Fixed SRAM: 2,288 bytes; 49 RAM
tiles and 240 stack bytes. Audio is still appended in the same single-file ROM,
and the sample pack is unchanged. All 47 kernel source hashes match the
baseline. Shared firmware is unchanged. There are no additional RAM tiles.

The expanded AVR fixture covers all 256 X velocity bytes, both seats, fractional
positions/velocities, both screen wraps, grounded/airborne updates, gravity
limits, ceiling rebound, troll height and invalid/out-of-range physics bounds.
It compares the boolean result, all 19 motion bytes, all 1,213 shared game RAM
bytes, boundary canaries, r1 and software carry. Isolated fixture cycle results
are not claims of equivalent whole-game speedups.

Report: default/native/iteration181-verification.json. Matching ROM/ELF/HEX,
budget/config and provenance: default/native/iteration181-build52/.
Reference suite: default/native/prediction52/prediction-assembly-verification.json.
Hardware testing is not claimed.

All 74,752 AVR comparisons pass with zero mismatches, including 32,768 physics
cases. The isolated integration fixture uses 27.7% fewer cycles; the input
fixture retains its 19.1% reduction. Sanitized host checks pass: 65,523 exact
movement comparisons, 11 conservative fallbacks, 256 queue cases and 260 delayed
UART grants. All 13 video scenes pass with zero pixel/sync/compositor errors;
peak measured stack is 185 bytes with 55 untouched. The paired actual ROMs
pass 105 matching completed game states, late join, solo wave-1 restart,
both-seat re-entry/quit, mixed audio and 48-byte stack guards. All 216 applied
prediction checkpoints preserve shared RAM/carry. UART errors: zero. Maximum
line cycle deviation: two. Current source provenance matches the built ROM.
