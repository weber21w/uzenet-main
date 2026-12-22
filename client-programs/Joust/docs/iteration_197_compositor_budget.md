# Small compositor-budget conversion, local build 68

Only the shared CompositorLines arithmetic moves to standalone AVR assembly,
in `tools/native_compositor_budget_avr.S`, exported as JoustCompositorLines.
Sprite admission and compositor-window waiting both call it. The retained C
expression remains available under JOUST_C_RENDER_REFERENCE.

The routine zero-extends both byte arguments into the 16-bit work sum, adds the
round-up constant seven, shifts by three and adds the three-line setup margin
plus four lines when sample-audio support is compiled. Both 16-bit addition wrap
and eight-bit result wrap match C. Only call-clobbered registers are used; no
persistent SRAM, saved registers or local stack storage are introduced.

Actual AVR comparisons cover every 16-bit work value with four combinations of
tile/blit counts, plus every byte tile/blit pair at six work boundaries. Both
compiled audio profiles pass: 655,360 cases each, 1,310,720 total. Checks include
r1 preservation and wrapping at 65,535 and the byte result boundary. Measured
callable helper time is 28 cycles versus 36 for C (22.2% fewer), including fixture
call/marker overhead. The previous game inlined the C expression, so this is
not evidence of a 22.2% whole-frame or former-call-site improvement.

Program is 61,018 bytes, saving 18 from build 67 and leaving 422 application
bytes. Fixed SRAM including alignment remains 2,282 bytes; 49 RAM tiles and
246 bytes available stack remain, against the 240-byte requirement. UZE size
and appended audio/four score-sector layout are unchanged. No kernel, shared
firmware, controller or audio runtime changes are included. Not hardware-tested.

Evidence: `default/native/iteration197-verification.json` and
`default/native/iteration197-build68`. Local only; public remains build 59.

The targeted actual-ROM rendering suite passes normal, crowded, hazards,
groundbirds and priority scenes: 2,520 video fields at 60 Hz. It reports zero
source-pixel mismatches, sync errors, compositor deadline overruns, cadence
misses, admission-count mismatches or retained-image failures. Minimum untouched
stack guard is 63 bytes.
