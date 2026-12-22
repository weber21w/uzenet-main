# Local build 115: input/chat request scheduling in assembly

`tools/native_net_next_request_avr.S` implements `JoustNet_NextRequest`, moving
the NEXT phase's chat/input scheduling out of C. Its C behavioral reference is
stored in `docs/reference/network_next_request.c.txt`, outside the ROM source
list. The helper is called at the original point in the pump. True means the
chat branch requires the pump to return immediately, even if request submission
is rejected. Other paths return false so later scheduling remains eligible.

The helper checks phase, pending reply and TX length before querying chat.
It preserves the low byte of the four-byte controller result across submission,
stores it in the request and zero-extended cursor, then appends that same input
to the live prediction queue only when the exchange is accepted. It reads the
queue after the request callback, preserving possible callback updates. Later
callback changes to cursor/request storage cannot change the saved input.

The prediction header retains its C append model for host/comparison tests;
it no longer supplies production append code. Prediction append is now assembly
here as well. Full/disabled queues retain
their original count and sample bits while setting the disabled prefix. Other
queues pack the input and insert its nibble at positions 0, 4 or 8 without a
variable-length shift loop. No extra persistent RAM is used, and only the input
path saves a register. Empty and chat paths save none. No work moves to another
game tick. The remaining pump, lifecycle and score wrappers still use C.

`tools/check_net_next_request_assembly.py` passes 81,920 AVR comparisons against
the C notes: 16,384 phase/serial/callback combinations plus every one of the
65,536 packed queue words with accepted input. The test compares full guarded
network state, return values, ordered callback arguments/state and the zero
register. Cases include rejected chat/input requests and callbacks that change
phase, serial state, cursor or prediction data while clobbering caller registers.
The worst reference case improves from 578 to 480 cycles, including synthetic
callback work. The standalone test helper occupies 164 bytes; the linked production helper
is 158 bytes after call relaxation. The final packaged program falls from
61,360 to 61,330 bytes, recovering 30 and leaving 110 free. The C pump is now
2,300 bytes. It retains 56 RAM tiles, 2,128 fixed SRAM bytes and 176 stack bytes.
Appended audio and SD score sectors are unchanged.

All 9,220 video fields pass with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends verify all 56
slots. Worst preparation is 79,234 cycles and composition is 100,954.
Actual attract play, SPI sample loading, synthesized fallback and the offline
build pass. Peak stack remains 150 bytes, leaving 26 untouched. Paired play
matches 138 completed states at 178 steps per peer, including late join,
both-seat re-entry, prediction isolation and BACK/QUIT. It reports zero UART
errors and a maximum two-cycle scanline deviation.

Runtime results and archived evidence are recorded in
`default/native/iteration245-verification.json` and
`default/native/iteration245-build115`. This is local build 115; published build
remains 106. Shared kernel and firmware are untouched. Physical hardware has
not been tested in this iteration.
