# Local build 116: network setup requests and configuration in assembly

`tools/native_net_setup_request_avr.S` implements `JoustNet_SetupRequest` and
owns the 25-byte flash object `JoustNet_Config`. The C pump calls the helper at
the original setup-scheduling position. The score-open helper reads the same
configuration through an extern flash declaration. Neither the setup body nor
the configuration initializer has a production C implementation now; both are
preserved in `docs/reference/network_setup_request.c.txt` for comparison.

The helper checks phase, pending reply and TX length before capturing the
request opcode and calling `JoustNet_Workspace`. Every active branch retains
that workspace callback, even when its returned buffer is unused. Format
negotiation branches on the captured opcode, while score flags and difficulty
are read after the callback. Uppercase formatting keeps the space replacement,
score-only mode requests score capabilities, and game setup copies all 25
configuration bytes before XORing the existing difficulty byte and submitting
the same START request. The protocol and compatibility-byte layout are unchanged.

The linked helper occupies 114 bytes and its flash configuration 25. The final
program grows from 61,330 to 61,342 bytes, leaving 98 free. The C pump is now
2,196 bytes. Persistent RAM is unchanged: 56 RAM tiles, 2,128 fixed SRAM bytes
and 176 stack bytes. Appended audio and SD score sectors are unchanged.

`tools/check_net_setup_request_assembly.py` passes 16,384 AVR comparisons against
the C notes. An independently compiled C initializer verifies all 25 flash bytes.
The test compares full game RAM, guarded network/workspace storage, ordered
callback arguments/state, and the zero register. It covers unrelated phases,
pending/TX-busy states, all three setup branches, accepted/rejected submission,
workspace selection, and caller-register clobbers. Workspace callbacks mutate
opcode, flags, phase, serial state and difficulty to verify when each is read.
Worst reference cost falls from 579 to 516 cycles, including synthetic callbacks.

All 9,220 video fields pass with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends verify all 56
slots. Worst preparation is 79,234 cycles and composition is 100,954.
Actual attract play, SPI sample loading, synthesized fallback and the offline
build pass. Peak stack remains 150 bytes, leaving 26 untouched. Paired play
matches 138 completed states at 178 steps per peer, including late join,
both-seat re-entry, prediction isolation and BACK/QUIT. It reports zero UART
errors and a maximum two-cycle scanline deviation.

Runtime results and archived evidence are recorded in
`default/native/iteration246-verification.json` and
`default/native/iteration246-build116`. This is local build 116; published build
remains 106. Shared kernel and firmware are untouched. Physical hardware has
not been tested in this iteration.
