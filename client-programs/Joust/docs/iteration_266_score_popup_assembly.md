# Iteration 266 - local build 136: floating score-popup assembly

`CreateScorePopupAtObjectLocation` now comes from
`tools/native_score_popup_avr.S`. Its original behavioral C and six-byte glyph
table remain as noncompiled notes in `docs/reference/score_popup.c.txt`.
Native builds exclude both C definitions; portable builds retain them.
The assembly object is included in the build and source-input digest.

The routine scans timer slots 11 down to 0 for the first zero. If all slots
are occupied it replaces slot 11. It publishes timer 30, then performs the
original unsigned vertical subtraction, optional wrapping Temp5F adjustment,
zone shift, and three horizontal coordinate bands. Only the chosen slot and
the original conditional Temp5F byte change. All timer widths are preserved.

The six glyphs are the arithmetic sequence B3, B7, BB, BF, C3, C7. For any byte
x, floor(x*171/1024) equals floor(x/6). Two AVR multiplies therefore produce
x modulo six with bounded work, followed by B3 + 4*remainder. The routine is a
leaf, uses caller-clobbered registers, restores r1 to zero and needs no local
stack or SRAM. Compile-time checks enforce twelve-slot parallel array offsets.

The linked routine is 106 bytes versus 156 C bytes in build 135. Its six-byte
table and the last 24-byte unsigned-byte division helper disappear. With fewer
C callers, LTO also shrinks JoustReadPackedRam from 64 to 32 bytes. Total program
saving is 112 bytes: 60940 bytes used, 500 free before the appended-audio region.
The packed-reader symbol still exists, so existing emulator layout detection
continues to select the native packed map. Future removal needs explicit care.

The independent AVR fixture compiles the retained C with direct native RAM
accesses and the original flash table/modulo expression. All 139264 cases pass:

- All 65536 raw Temp5E/Temp5F coordinate pairs.
- All 65536 raw score-byte/vertical-coordinate pairs.
- All 4096 free/busy masks twice, with busy timers 1 and 255.

Coordinate and score sweeps also vary the timer masks, timer values and stale
slot contents. Each comparison checks all 1037 physical RAM bytes, two guard
bytes and r1. Fixtures explicitly define JOUST_PACKED_BIRD_FLAGS=1 and assert
JO_RAM_BYTES==1037. The checker and finalizer independently inspect successful
completion counters, status/error bytes and fixture storage size. Every batch
has a lower measured maximum; worst observed call is 170 assembly versus 250
reference-C cycles. These are fixture measurements, not whole-frame costs.

Build-135 and build-136 AVR Frame replay compares all physical game RAM plus
emulated carry over 96 live fixtures and 384 updates. Portable packed/unpacked
parity covers 19200 frames. Runtime validation uses the user's current CUEX
70a80ad5dff491d4dab2b171fa5c2160883f5085, in the retained isolated OpenSSL build;
remote HEAD and executable hash are checked again. All runtime ROM tests use
an explicit 16-byte stack guard.

The final evidence covers 9220 video fields, source pixels for both full 60-tile
pools, paired play/reentry/prediction, attract mode, offline compilation,
sampled audio and all 19 synthesized effects with and without SPI RAM. Worst
preparation/composition remain 75003/97936 cycles, as in build 135. Peak measured
stack use is 150 bytes, leaving 26 untouched. SRAM is
unchanged: 2000 fixed bytes, 1920 tile bytes and the 176-byte stack reserve.
Shared kernel and firmware are unchanged. Earlier score/life fixture results
and live TLS results remain labelled historical evidence. Score submission
is still unverified because the current CUEX score adapter is absent.

ROM: `default/JOUST78.UZE` (187904 bytes), SHA-256
`731a9e9ac1294c943b76aff7a692d6de1aa903f152a0e1a19f4d7248d403eca1`.
Evidence: `default/native/iteration266-verification.json` and hashed archive
`default/native/iteration266-build136/`. Public build remains 106.
