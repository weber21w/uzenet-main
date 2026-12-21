# Renderer optimization preview (first pass)

For the current continuation, see [the second pass](RENDERER_OPTIMIZATION_2.md).

This preview keeps the 64-view world-space table, all game controls, fixed-point
physics and power-r1 crossplay. The current public download remains build 4.

The busiest four seconds of the same full-power break improve from 17.25 to
22.25 newly published frames/second. Physics progresses near its 22 Hz target
through that interval; the earlier 17 Hz slowdown and subsequent 36 Hz catch-up
burst are substantially reduced. Counters are measured against emulated video
fields, not wall-clock speed of an unthrottled emulator.

| Controller-driven scenario | Published build 4 | Optimized preview |
| --- | ---: | ---: |
| Busy opening, first four seconds: new frames/sec | 17.25 | 22.25 |
| Title demo: new frames/sec, 15-second sample | 17.067 | 18.8 |
| Manual rotation: new frames/sec, 10-second sample | 13.9 | 16.0 |
| Manual rotation: camera yaw steps/sec | 7.0 | 9.7 |
| Title orbit: camera yaw steps/sec | 4.667 | 5.0 |
| Whole 9.3-second break: new frames/sec | 18.817 | 18.817 |

The last row is deliberately included: near-rest balls often occupy the same
screen pixels for multiple physics steps, and an unchanged framebuffer is not
republished. Optimizing the busy interval improves pacing without artificially
counting duplicate frames as new pictures. Video output remains 60 Hz and the
simulation target remains 22 Hz.

A profiler of the published break attributes about 49% of cycles to the video
engine and 12% to the existing audio engine. Those timing-critical assembly
routines remain frozen. The changes address work in the remaining CPU window:

- A locked shot expands its background once into SPI RAM bank zero at
  0x9000..0xb3ff during the cue stroke. Dirty ball spans then read the exact
  required bytes, rather than decoding a 32-byte RLE row for every small span.
  The practice reservation at 0x8000..0x8fff remains separate.
- Full-width rows now use `bitmap_blit.S`: an AVR assembly RLE expander that
  fills packed pixel pairs and performs an in-place nibble-correct reflection.
  It uses only call-clobbered registers, leaves r1 untouched, accesses no SPI
  registers and never masks interrupts. The portable implementation remains
  the host-test oracle. Partial spans retain the clipped C path.
- The presentation adapter clears a compact logical table map with two fills;
  the projected geometry already resides in the SPI cache. Ordinary table
  rows skip repeated UI checks when they contain no HUD or font tiles.
- Faceted balls omit sprite-orientation frame-key calculations. All Ball
  normals and physical angular velocities continue updating identically.
- Projection uses exact 16-bit division when the numerator fits, with the
  original signed wide-division path for larger off-table coordinates.
- Camera deadlines preserve the intended phase and no longer reset on an
  idle view, avoiding an extra delay before the next manual camera step.

The non-LTO wire helper objects emit local prologues and epilogues to avoid
AVR GCC/binutils short jumps to distant shared epilogues at this ROM layout.
Their source and protocol are unchanged. No collision, cloth, pocket or shot
arithmetic was modified. The shared compatibility ID remains 0x9f9e1acd.

Validation checks both compressed and expanded backgrounds against the
independent 64-view raster oracle, projection fast-path boundaries, both
framebuffer banks, dirty restoration, UI glyphs, interrupted SPI and the
practice canary. The AVR test also compares actual assembly-rendered title
pixels outside the moving object bounds against independent backgrounds at
all 64 angles, with static and main-stack guards active. Other native tests
cover the full title rack, clean starts, both mouse ports and crossplay.

This remains a local preview. Evidence is from actual AVR emulation and private
real TLS services; it does not establish a new physical-console or public-WAN
qualification. Exact cartridge checksums and receipts accompany the preview.

The candidate SHA-256 is `f26c8dafc641dc0924423c0eeb3d2c240e1c71df031044fb6a772410745a8e84`.
It uses 60,404 program bytes and 3,248 static SRAM bytes, compared with
61,068 and 3,263 in build 4. The complete padded cartridge is still
61,992 bytes. Native completed-frame redraws peaked at three video fields
(50 ms), compared with four in the build-4 qualification. Both the 64-byte
static guard and 16-byte main-stack margin watches stayed clear.

The full attract rack, all menu transitions and clean game starts passed on
this exact image. A complete six-shot mixed match with published Uze8Ball
build 8 passed over private TLS, with identical Ball/Match bytes after every
shot and the same final winner. Camera gestures changed only the presentation.
