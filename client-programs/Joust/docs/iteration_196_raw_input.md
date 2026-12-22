# Small raw-input conversion, local build 67

Only UzeboxInput_ReadRaw moves to standalone AVR assembly in this pass, within
`tools/native_uzebox_input_avr.S`. It reads the private kernel's one-byte state
for P0, calls the existing JoustMapController8, retains P0 in the struct-return
registers and tail-jumps to the mapper for P1. That mapper's r18/r24/r25 clobber
contract leaves the retained P0 bytes intact. Both returned upper bytes are zero.
No saved registers, persistent scratch or local stack frame are needed.

Sampling is still per-port, with interrupts allowed between the two reads, as
in the old C reader. Button meanings and packet format are unchanged. The old
C reader remains outside native AVR builds. The existing policy fixture uses an
explicit test-only raw-reader stub so it can still inject full 16-bit words for
RESET and ignored-upper-bit checks. Production always uses the new assembly.

The actual AVR raw-reader fixture exhausts all 65,536 pairs of controller bytes,
checking the complete four-byte result and r1. All pass. The existing policy
fixture also passes 196,609 mapper cases and 196,608 read/apply cases.

The raw reader itself shrinks from 34 to 14 linked bytes. The now-unused kernel
ReadJoypad entry is removed by section collection; including call relaxation,
the complete program saves 36 bytes. Program is 61,036 bytes, leaving 404
application bytes. SRAM is unchanged: 2,282 fixed bytes including alignment,
49 RAM tiles and 246 bytes for stack, with 240 required. Audio, renderer, shared
kernel and firmware source are unchanged. UZE layout stays 187,904 bytes with
identical appended audio and four score sectors. Not tested on physical hardware.

An initial progress-bar experiment was discarded because call placement made
the complete ROM larger despite a smaller helper. The C loading bar and audio
runtime sources are restored exactly to build 66; that experiment is not shipped.

Final evidence: `default/native/iteration196-verification.json` and
`default/native/iteration196-build67`. Local build 67; public remains build 59.

Actual-ROM controls/SD-score checks pass both-seat initials entry, letter wrap,
BACK, START confirmation, all eight dismissal buttons, re-entry, ranking and
reset persistence. The 48-byte stack guard remains intact. Program/audio and
neighboring score tables are not changed by saves.
