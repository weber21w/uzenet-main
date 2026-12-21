# Second renderer and arithmetic optimization preview

Historical second-pass measurements. [Current arithmetic preview](RENDERER_OPTIMIZATION_3.md).

This continues the first optimization preview. This candidate has not been
published by this task and uses the same power-r1 compatibility ID.

Changes in this pass:

- Mirrored scanlines are expanded directly from right to left by the AVR
  decoder. The extra whole-row reversal is removed. In the same camera
  benchmark, average executed cycles per expanded row fall from about 933 to
  635 (32% less).
- Ball damage uses the real diameter plus the contact shadow, rather than an
  unconditional 8x8 box. A camera invalidation sets full-row masks directly
  and avoids marking all ball bounds a second time.
- The timestep and dynamic fixed-point products use a common AVR routine.
  It computes the complete signed 48-bit product before arithmetic Q16
  truncation. Negation occurs before truncation, preserving negative rounding.
  Unit-factor special cases, operand swapping and the general wide fallback
  retain their existing behavior.

For a signed value V and an unsigned 16-bit factor C, the previous expression
splits V into a signed high word and an unsigned low word:

    floor(V*C/65536) = high(V)*C + floor(low(V)*C/65536)

The assembly returns exactly the same upper 32 bits. It uses call-clobbered
registers, restores the AVR zero register and leaves interrupts enabled.
No coefficient, collision rule, integration step, normal update, Ball layout,
input packet or transport field is changed. Both assembly source and the
reviewed C/header hashes are pinned in shared-core.json.

The standalone AVR oracle compares the actual helper and FX_MUL wrapper
against an independent int64_t expression. It covers 25,056 boundary and
pseudorandom cases, both signs, zero, full-range values, unit factors and the
wide fallback; it also checks r1 stays zero. It performs no game-state writes.
Run it after building packrom with:

    python3 tools/test_avr_fixed_mul.py --emulator /path/to/cuzebox --work-dir /new/test/directory

Graphics tests still cover dirty versus complete redraws, both buffers,
interrupted SPI and the independent 64-view raster. Native checks compare
actual assembly-rendered frames against those references, complete the title
rack and exercise mice, menus and clean starts. A mixed 2D/3D match checks all
Ball and Match bytes after every shot.

The camera benchmark now samples the committed framebuffer pose every video
field. The older six-field sampling could miss intermediate views. Current
receipts record both angular steps and actual committed view changes, and the
comparison is rerun on both versions with the same method. Frame rates count
completed framebuffer publications; unchanged or repeated pictures can occur
at that rate, so camera-view refresh is reported separately.

Measured against the previous preview on the same controller sequence:

| Measurement | Previous preview | This preview |
| --- | ---: | ---: |
| Title completed frames/sec | 18.8 | 18.933 |
| Manual rotation completed frames/sec | 16.0 | 17.6 |
| Manual committed view changes/sec | 9.8 | 9.9 |
| Whole-break completed frames/sec | 18.817 | 18.817 |

The first four busy break seconds still average 22.25 completed frames/sec.
The new sample advances physics at 22 updates/sec in each of those four
one-second windows. The 22 Hz simulation target remains unchanged. Peak
observed redraw latency remains three video fields.

All native, arithmetic and host checks passed, including the complete six-shot
mixed match over private TLS. Static and main-stack guard watches stayed clear.
The cartridge is 61,992 bytes, with 60,552 program bytes and 3,248 static SRAM
bytes. SHA-256: `07d1a12ae263f1a04094ba7eab2680100d58c903dc88b47f1602746ab2c10603`.

The renamed canonical `3dBilliards` build has SHA-256
`3163c991a29bd6095991a4e8e466299cac2903bd0124cff238852752f723d0b6`.
Its AVR program and appended payload match the tested standalone preview
byte for byte; only header bytes 23-24 differ for the corrected title spelling.

This is AVR-emulator evidence, not a new hardware or public-WAN qualification.
