# Build 163: native state and view data in assembly

The native build no longer compiles `src/ram.c`, `src/pterry.c`, or
`src/view_tilesprites.c`. The portable sources remain available for host
builds and as generator inputs. The build emits the existing scenery and
Pterry byte tables as assembly, and the finalizer compares all eleven
tables with their linked build 162 bytes. The static-view pointer table,
background patch visitor, and game RAM allocation now come from
`tools/native_data_avr.S`. The local-score workspace entry is an assembly
alias for the existing borrower. The old C wrappers are preserved in
`docs/reference/native_data_build162.c.txt`.

The private linker places game RAM after the remaining common
allocations. An initial build put the chat buffer across the emulator's
SRAM trace wrap point; the corrected build retains chat at its build 162
address and leaves BSS end and available stack unchanged. Cold boot still
zeros game RAM with the rest of BSS.

Flash drops from 61,056 to 61,046 bytes, leaving 394 bytes free. The build
keeps 60 Hz video, 62 RAM tiles, 177 stack bytes available and the full
176-byte reserve. Runtime tests use a 16-byte stack guard.

Evidence: `default/native/iteration293-verification.json` and
`default/native/iteration293-build163/`. Verification covers 12,220 video
fields, gameplay replay, paired play, persistent SD scores, audio, and
both offline build profiles. Both online peers need build 163. Distribute
only the padded `default/JOUST78.UZE` with embedded assets. Nothing was
published. Production C still remains elsewhere.
