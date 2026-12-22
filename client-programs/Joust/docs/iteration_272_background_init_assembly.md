# Iteration 272: native background initialization in assembly (local build 142)

`UpdateDLWithBackgroundSprites` now comes from
`tools/native_background_init_avr.S` in the production native packed profile.
The original C is retained under its explicit reference/profile guard in
`src/render.c` and in `docs/reference/native_background_init.c.txt`.

The routine links at 82 bytes versus 166 C bytes, saving 84 bytes overall.
Program size is 60800 bytes, leaving 640 before appended audio. The six original
33-byte background tables are replaced by one 198-byte scatter table. Bird and
rider palette tables remain shared with their existing users. The generic
packed-RAM writer still links for other callers.

`tools/native_background_init_codegen.py` generates each checked physical
destination and its original four bytes from `src/tables.c` and the native RAM
map. Generation rejects any four-byte span outside one mapped region. Rows keep
their original ascending order. The two disjoint palette spans are copied
directly, then RenderListCount becomes 255 and RenderListDirty becomes zero.
There are no callbacks, interrupt masks, callee-saved registers, or stack locals.
The C initializer previously saved four local register bytes and called the
generic writer and checked translator for its fixed destinations.

Keep the assembly source before palette/WaitVsync in the link list. Placing it
after WaitVsync lengthens both flag calls. The final build preserves the 30-byte
WaitVsync and the short UART reader calls. The unpacked native fixture profile
retains its C fallback. Portable rendering is unchanged.

## Verification

All 1024 AVR comparisons pass. Four initial RAM pattern families exercise every
initial byte value at every physical position, compare all 1037 game bytes and
both guards, preserve every carry-byte value, and check r1. The C oracle uses
the original tables, generic assembly writer and production checked translator.
Worst fixture cost is 1208 versus 68006 C cycles in every batch. These are
initializer fixture measurements, not a change to frame or video rates.

The finalizer independently reconstructs the scatter bytes from the build-141
ROM's six original linked tables and its archived RAM map. It checks all 198
current ROM bytes, both shared palette tables, and every fixture's complete
final guarded memory. The table and routine have no new SRAM cost.

The required CUEX remote HEAD remains
`70a80ad5dff491d4dab2b171fa5c2160883f5085`. Tests use the isolated OpenSSL,
Timer1/GPIO build, executable SHA-256
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.

The full video suite covers 9220 fields and all tile slots 0..59 with both audio
backends. Observed preparation/composition maxima are 74988/97927 cycles.
Full game RAM and carry match build 141 over 96 fixtures and 384 AVR Frame
updates; portable parity covers 19200 frames. Attract mode, paired play with
late join/reentry/prediction/menus, offline build, sample loading and all 19
synthesized effects pass. Explicit no-SPI boots pass with and without BL5.
The 60 RAM tiles, 176-byte reserve and explicit 16-byte test guard remain;
measured peak stack is 150 bytes, leaving 26 untouched.

`tools/finalize_background_init142.py` audits the entire unchanged build-141
archive, source guard and references, both source provenance digests, current
machine code, shared/private kernel hashes and all current test outputs.
Evidence is `default/native/iteration272-verification.json` and
`default/native/iteration272-build142/`.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`f8e198a461e8ad7aefb3426c652efe1aa9374dd83e9e4a08ce4d3643d4fca52c`.
Appended audio and score sectors are unchanged. Nothing published; public build
remains 106. Hardware remains untested. Live TLS evidence remains historical
build 128; CUEX still lacks the score adapter, so end-to-end scores remain
unverified. Shared kernel and firmware were not changed.
