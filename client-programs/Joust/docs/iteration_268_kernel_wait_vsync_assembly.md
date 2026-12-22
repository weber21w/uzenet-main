# Iteration 268 - local build 138: private-kernel frame-wait assembly

`WaitVsync` now comes from `tools/native_wait_vsync_avr.S`. The original private
kernel C is retained under `docs/reference/kernel_wait_vsync.c.txt` and excluded
from native AVR builds. Portable/reference builds retain that implementation.
The new assembly source is part of the build's source-provenance digest.

Signed zero/negative counts return without flag calls or local stack use.
For positive counts, the routine polls GetVsyncFlag until any nonzero byte,
then calls ClearVsyncFlag once and decrements the remaining count. An already
set flag is consumed on the first poll. There is no entry clear. Both callbacks
may clobber all caller registers. The remaining count uses two saved registers,
replacing the C implementation's count plus index and four saved registers.
The Y register pair supports a single SBIW instruction for each decrement.
No shared kernel or firmware changed. The private uzeboxCore.c is unchanged.

The linked helper shrinks from 44 to 30 bytes, including relaxed calls to the
nearby flag helpers. The two calls in the unchanged C Stop implementation
become longer, adding four bytes. Total program saving is ten bytes:
60926 used, 514 free before appended audio. Appended audio/score sectors are
unchanged. Fixed SRAM stays 2000 bytes, 60 tiles use 1920 bytes, and the required
stack reserve remains 176 bytes. The helper saves two bytes of local stack.

All 106641 AVR comparisons with retained C pass:

- 8192 mixed count/poll cases.
- Every negative 16-bit signed count, plus an explicit zero case.
- All 65536 byte-count/ready-byte pairs; ready zero is mapped to 128. Every
  nonzero ready byte is covered; actual zero polls are injected separately.
- Counts 256, 257, 511, 512, 513, 1023, 1024, 32766 and 32767, each with
  four busy-poll delays and ready bytes 1, 127, 128 and 255.

Callbacks inject zero to three busy polls before each ready result, mutate game
RAM, clobber caller registers and maintain an order-sensitive digest. Tests
compare all 1037 game bytes and guards, polling/clear counts, digest, callback
state and r1. Expected callback counts are also checked independently of C.
The packed native map is explicit and asserted; all 23 fixture completions are
independently audited and their ELF/HEX/SRAM files archived. Every batch has a
lower maximum. The longest fixture call is 13925996 versus 14057076 C cycles,
including 32767 synthetic waits. This measures loop overhead across many waits,
not a real frame/tick duration. Video stays at 60 Hz.

The retained build-137 generated engine in the earlier offline build matches
the current engine exactly after removing only the new native compile guard.
That original snapshot is archived as `baseline137-engine.c.txt`. The finalizer
checks the match and the retained function text. It also verifies baseline ROM
and archive hashes, current source snapshots, no linked C test reference, current
ROM/HEX identity, appended tails and SRAM/stack budgets.

Runtime validation uses the user's current CUEX
70a80ad5dff491d4dab2b171fa5c2160883f5085 in the isolated OpenSSL test build.
Remote HEAD and executable SHA are checked again. All runtime ROM tests use an
explicit 16-byte stack guard. Validation covers 19200 portable parity frames,
384 full-state AVR updates against build 137, the 9220-field video suite and
source pixels for both full
60-tile pools, paired play/reentry/prediction, attract mode, offline compilation,
sampled audio and all 19 synthesized effects with and without SPI RAM.
Worst preparation/composition stay 75003/97936 cycles; peak measured stack stays
150 bytes with 26 untouched. Physical hardware remains untested; score submission
remains unverified due to
the missing CUEX score adapter. Historical TLS and earlier conversion fixtures
stay labelled with their original builds.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`6058fc04b6ca163ee58090e308112cfe8599b4dced0bc9b9226a7ca0bfabf4e5`.
Evidence: `default/native/iteration268-verification.json` and hashed archive
`default/native/iteration268-build138/`. Public build remains 106.
