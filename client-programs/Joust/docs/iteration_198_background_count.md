# Small background-occupancy conversion, local build 69

Only the seeded-background occupancy count moves to standalone assembly in
`tools/native_background_count_avr.S`, exported as JoustCountBackgroundCells.
It clears the least significant set bit from a register copy with v & (v-1),
counting only occupied cells. The bitmap is read-only. Length zero returns zero
without touching memory, and the returned count wraps modulo 256 as before.
Only caller-clobbered registers are used, with no scratch SRAM or stack frame.

After seeding background patches/shake spans, joust_native_build_view publishes
the resulting count once to joust_native_sprite_overflow. That byte is owned
by foreground code; no interrupt handler reads/writes it. Its previous initial
zero and later admission/overflow handling are retained. This replaces the old
volatile increment after each occupied bit without changing the final value.

The actual AVR fixture compares against the former eight-bit-tests-per-byte
operation. It covers all 256 byte values individually at each of the 58 native
positions (14,848 cases), all uniform bytes (256), and every length 0..255 with
four sparse/dense/mixed patterns (1,024), plus null/empty input. All 16,129 cases
pass, with r1, the full bitmap and surrounding guards checked. Counts exceeding
255 retain their original byte wrap.

Measured corpus totals are 13,471,752 assembly cycles versus 274,908,672 C cycles.
Most cases are sparse impulse bitmaps, so this 95.1% helper reduction should not
be interpreted as a whole-frame improvement or a uniform gain for all densities.
The independent C reference retains volatile increments as the previous code did.

Program is 61,002 bytes, saving 16 from build 68 and leaving 438 application
bytes. Fixed SRAM including alignment remains 2,282 bytes, with 49 RAM tiles
and 246 bytes available stack against a 240-byte requirement. UZE size and the
appended audio/four score sectors are unchanged. Kernel, firmware, audio and
controller sources are unchanged this pass. Not tested on physical hardware.

Evidence: `default/native/iteration198-verification.json` and
`default/native/iteration198-build69`. Local only; public remains build 59.

Five targeted actual-ROM scenes pass (normal, crowded, hazards, groundbirds,
priority): 2,520 video fields at 60 Hz, with zero source-pixel mismatches, sync
errors, compositor deadline overruns, cadence misses, admission-count mismatches
or retained-image failures. Minimum untouched stack guard is 64 bytes.
