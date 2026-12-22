# Small shake-span marker conversion, local build 70

Only mark_shake moves to standalone AVR assembly, exported as JoustMarkShakeSpan
in `tools/native_background_count_avr.S`. The visitor callback ABI and ignored
context/shift arguments are unchanged. Initial cell address and bit mask are
computed once; each marked cell advances the mask, advancing the bitmap pointer
only when crossing a byte. Existing bits outside the requested span survive.
Empty/reversed spans return without touching memory. Grid columns remain 0..19.

The original C marker is retained in the actual AVR comparison fixture. Tests
cover every left/right endpoint pair across 24 rows with zero, full, alternating
and mixed initial bitmap bytes, varying ignored context and shift arguments.
All 38,400 cases pass, including empty spans. The full bitmap, surrounding guards
and r1 are checked. No saved registers, scratch SRAM or stack frame are required;
the ignored callee-saved shift register is untouched.

The timing fixture uses memory barriers around marker stores and disables IPA
argument removal to keep the reference callback ABI intact. Total measured
helper cycles are 3,366,720 for assembly versus 9,179,520 for C (63.3% fewer),
with worst calls 294 versus 1,127. This measures the helper over the tested
span mix, including empty spans, not a whole-frame percentage.

Program is 60,998 bytes, saving four from build 69 and leaving 442 application
bytes. SRAM remains 2,282 fixed bytes including alignment, 49 RAM tiles and
246 bytes available stack against a 240-byte requirement. UZE size and appended
audio/four score sectors remain unchanged. No kernel, firmware, audio, gameplay
or controller-source changes are included. Not tested on physical hardware.

Make noted a 0.17-second future Makefile timestamp. The native Python builder
still compiled and linked the complete program, then packed the ROM normally;
validation uses that final ELF/ROM, rather than relying on target timestamps.

Evidence: `default/native/iteration199-verification.json` and
`default/native/iteration199-build70`. Local only; public remains build 59.

The targeted renderer suite passes normal, offsets, hazards, groundbirds and
priority scenes: 2,520 video fields at 60 Hz, zero source-pixel mismatches, sync
errors, compositor deadline overruns, cadence misses, admission-count mismatches
or retained-image failures. Hazards exercises the four platform-shake spans.
Minimum untouched stack guard is 64 bytes. The packaged program bytes
are also verified against the final ELF's flash image.
