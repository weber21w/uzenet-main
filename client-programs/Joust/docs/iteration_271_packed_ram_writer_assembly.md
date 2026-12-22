# Iteration 271: packed RAM writer in assembly (local build 141)

`JoustWritePackedRam` now comes from `tools/native_packed_ram_writer_avr.S`.
Its C implementation remains behind the native exclusion guard in `src/ram.c`
and as noncompiled reference in `docs/reference/packed_ram_writer.c.txt`.
The assembly routine is 86 bytes versus 106 C bytes. Call relocation costs ten
bytes elsewhere, so the program saves ten bytes overall: 60884 bytes, 556 free
before appended audio. No SRAM is added.

The writer subtracts successive interval bases from the address in place. Each
test compares the full unsigned word, preserving underflow and high-byte alias
rejection. Matching addresses add their encoded field base and tail-call the
existing packed writer. The direct path restores the exact original address,
saves the value byte across the checked translator, and writes its returned
physical index. It saves one local byte only on that path, just as the C routine
did. No callee-saved registers or interrupt masking are introduced.

The reader remains compiled C and still specializes to 32 bytes under LTO.
Private kernel and firmware sources are unchanged. All 60 RAM tiles and the
176-byte stack reserve remain, with an explicit 16-byte runtime guard.

## Verification

The user's current CUEX remote HEAD remains
`70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the isolated OpenSSL,
Timer1/GPIO build, executable SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.

All 393216 fixture comparisons pass in 48 ELF/HEX/SRAM batches. They cover every
16-bit address word and every flag/value pair for each of the five packed
fields. Slot rotation covers all 80 logical packed addresses. The fixture
translator makes every address safe, records exact forwarding and clobbers
caller registers. Entire 1037-byte physical RAM and both guards, callback
counts/addresses and r1 are checked per case. The archive finalizer independently
checks completion and the full final guarded memory of every fixture.

Packed-path maxima by field are 44/52/58/70/75 cycles versus 47/58/65/78/84 C.
The synthetic translator sweep peaks at 296 versus 300 cycles. Every batch
maximum improves. These are fixture timings, not frame costs.

The full 9220-field video suite passes cadence and source-pixel comparisons,
including all tile slots 0..59 with both audio backends. Observed preparation and
composition maxima are 74993/97927 cycles, versus 75003/97936 for build 140.
Full physical game state and carry match build 140 over 96 fixtures and 384 AVR
Frame updates; portable parity passes 19200 frames. Attract mode, offline build,
sample loading and all 19 synthesized effects pass. Explicit no-SPI boots pass
with and without BL5. Measured peak stack is 150 bytes, leaving 26 untouched.
Paired play covers late join, reentry, prediction, names and BACK/QUIT.

`tools/finalize_packed_writer141.py` verifies the entire unchanged build-140
archive, current machine code, shared/private kernel hashes and both source
provenance digests. Build 140 did not archive ram.c separately. Its normalized
pre-conversion text is retained as `docs/reference/packed_ram_build140.c.txt`;
reconstructing the complete archived source digest proves this text belongs to
that build. Current archive sources include every provenance input and the audio
pack, plus tests, references and documentation.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`82b79d9f97302eb83e6c407c1ac71c22acdd334ebee8f5b0c5ce9f13a1ed293b`.
Evidence: `default/native/iteration271-verification.json` and
`default/native/iteration271-build141/`.

Nothing published; public build remains 106. Hardware remains untested. Live TLS
evidence is historical build 128. Scores remain unverified because CUEX lacks
the score-service adapter; no new live score or certificate test is claimed.
