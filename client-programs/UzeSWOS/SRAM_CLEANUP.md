# Pass 11A SRAM cleanup

Target-side motivation: Pass 11 was reported as 3914 / 4096 static SRAM bytes,
leaving only 182 bytes before runtime stack use.

Changes in 11A:

- Every HUD/status/tactic string consumed by `HUD_Text()` is now emitted with
  AVR `PSTR()` and read with `pgm_read_byte()`. The unique literal payload in
  this file is roughly 402 bytes including terminators before any compiler
  literal merging.
- The 11-byte defensive `markRole` table is now `PROGMEM` and accessed through
  `RD8()`.
- The 28x2 HUD remains double buffered. Saving its second 57-byte page was
  rejected because the video core latches one page for the complete active
  field while foreground may be constructing the next HUD. Keeping that
  ownership contract is safer than spending the last few dozen bytes of SRAM.
- Match state, 30 Hz scheduler, tactics, graphics, framebuffer and the Pass 10H
  NEW/NEW/NEXT/NEXT presentation handshake are otherwise unchanged.

Expected static-SRAM recovery is approximately 400+ bytes. Exact AVR results
must come from `make clean && make`, because compiler/linker string merging can
change the pre-cleanup `.data` total.

Use `make ram-report` after building to see the largest remaining SRAM symbols.
