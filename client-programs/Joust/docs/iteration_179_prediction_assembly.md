# Iteration 179: prediction leaf routines in AVR assembly

Published v1 development build 50. Public download SHA-256 verified. Previous build 46 is retained.

JoustPreview_Load and JoustPreview_Ground now use standalone AVR in
`tools/native_prediction_avr.S`. The first copies 19 bytes from compact game
arrays into temporary motion, sharing source-pointer adjustments. The second
handles grounded footstep animation and skid deceleration in that temporary
motion. Both are leaf routines, use caller-saved registers, preserve r1 and
software carry, and allocate no private RAM or stack frame.

`joust_prediction_fields.h` defines byte offsets shared by C and assembly;
compile-time offsetof checks cover every field. The builder includes both new
sources in provenance and generates the compact P0LastFire offset from the
original address map. Portable C implementations remain available for host
checks and independent AVR reference builds. The two-step bound, guards,
queue, authoritative simulation and rendering policy are unchanged.

Program size is 60,162 bytes, 16 fewer than build 49; application flash free
is 1,278 bytes. Fixed SRAM remains 2,288 bytes, with 49 RAM tiles and exactly
240 bytes of stack space. The 123,804-byte appended sample pack is identical.
All 47 kernel source hashes match the existing baseline. Shared firmware was
not edited. This is a small code-size improvement; it does not add RAM tiles.

Validation and measured isolated cycle results are recorded in
`default/native/iteration179-verification.json` and
`default/native/prediction50/prediction-assembly-verification.json`.
The latter compares real AVR instructions against retained C and checks all
1,213 shared RAM bytes, temporary-motion results, boundary canaries, r1 and
software carry. Its isolated -Os cycle comparison is not a whole-game speedup.
Matching ROM/ELF/HEX, budget/config and provenance are archived in
`default/native/iteration179-build50/`. Hardware testing is not claimed.

The 9,216 real-AVR comparisons pass with zero mismatches: 1,024 complete
state copies and 8,192 ground updates. The isolated copy takes 133 versus
148 cycles (10.1% fewer); ground cases use 3.5% fewer cycles in aggregate,
including 4,096 airborne no-op cases with equal timing. Sanitized host checks
also pass: 65,523 exact motion steps, 11 conservative fallbacks, 256 queue
cases and 260 delayed UART grants across both seats.

All 13 video scenes pass with zero source-pixel mismatches, bad sync frames or
compositor overruns at 60 Hz video / 30 Hz composition. Peak measured stack is
185 of 240 bytes, leaving 55 bytes untouched. The actual-ROM paired run passes
105 matching completed states, late join at frame 40, solo wave-1 restart,
both-seat re-entry/quit, mixed sample/synth audio and 48-byte stack guards.
It observes 216 applied prediction checkpoints with unchanged shared RAM/carry
and only the assigned local player previewed. UART errors: zero. Maximum line
cycle deviation: two. The current source provenance matches the built ROM.

Published release: https://uzenet.us/downloads/joust-v1-development-build50/
