# Local build 105: rendering loop in assembly

`tools/native_main_avr.S` now owns the complete repeating logic/blit-field
sequence. `main()` performs boot setup and enters its nonreturning assembly
loop. The C loop remains behind `JOUST_C_MAIN_REFERENCE`, also serving as the
independent reference extracted by the AVR parity test.

The loop preserves audio service, input sampling, the compositor recovery
window, chat updates, palette transitions, retained-image fields, background
visitors, HUD packing, sprite composition, menu overlays, and all timing
markers. Palette ownership stays in a call-preserved register; no SRAM byte
is added. VRAM clearing writes two cells per iteration, reducing its work to
four cycles per cell. The clear size derives from the configured tile grid.
Conditional audio/network calls retain the offline build paths.

The menu painter remains C. Its constant tile callback is preserved in
`JoustNativeDrawFrontend`, allowing the same compiler specialization as before.
The front-end state gate also remains C; it should be converted separately
with exhaustive state/input parity tests. No shared kernel or firmware changes
are included in this build.

The assembly loop occupies 256 flash bytes. Boot `main()` occupies 360; the
menu painter occupies 944 and `FrontendFrameGate` occupies 806. Application
flash is 61,298 bytes, leaving 142, four fewer free bytes than build 104 after
linker layout. Fixed SRAM remains 2,128 bytes, with 54 RAM tiles and 240 bytes
reserved for the stack. The appended audio and score sectors are unchanged.

Verification is recorded in `default/native/iteration235-verification.json`:

- 1,024 AVR comparisons against the retained C rendering loop, including
  callback arguments/order, register clobbers, palette ownership, mode changes
  during callbacks, complete VRAM clearing, and the zero-register invariant.
- Worst harness iteration: 3,774 assembly cycles versus 4,702 C cycles, a
  928-cycle reduction. These exclude real callback workloads and interrupts;
  actual video tests measure the full compositor separately.
- Video stress scenes cover the complete 54-tile pool, title, score area,
  chat, crowded gameplay, hazards, and the two-player wave-20 attract demo.
- Actual-ROM menu/attract and paired-console networking tests cover ordinary
  game startup, late join, prediction isolation, BACK, and QUIT.
- The synthesized-audio full-pool scene and a separate offline build are
  checked as well.

Across 9,220 video fields, there were no sync failures, compositor overruns,
cadence misses, retained-image failures, or source-pixel mismatches. Worst
preparation was 77,395 cycles and worst composition was 100,973. Peak rendering
stack usage was 150 bytes, leaving 90 untouched (build 104 peaked at 155).

Build 105 is local development only. Publication remains build 59. These are
emulator checks; physical hardware has not been tested in this iteration.

