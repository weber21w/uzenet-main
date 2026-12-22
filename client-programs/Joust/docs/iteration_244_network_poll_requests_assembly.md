# Local build 114: network retry scheduling in assembly

`tools/native_net_poll_requests_avr.S` implements `JoustNet_PollRequests`, moving
five consecutive scheduling blocks from the network pump into assembly:
compact-status polling, lobby/input retry, player-name refresh, FINISH_NEXT,
and barrier/finish/end retry. It is called at the same point in the pump,
after setup requests and before join-state upload/download scheduling.

Each block reloads phase and checks both pending reply and transmit length.
Requests may change those values, so subsequent blocks still execute in their
original order and inspect fresh state. Compact-status, lobby/input and terminal
barrier retries restore the original application timestamp even when submission
is rejected. Name refresh toggles the requested seat based on the current
request argument and retains the eight-character limit. FINISH_NEXT preserves
its original opportunity to fall through into END retry when the request leaves
the serial state idle. No work is deferred to a later game tick.

The scheduler saves two registers for timestamp preservation and uses no new
persistent RAM. Compile-time ABI checks cover its phases and wire opcodes. Its
C blocks are preserved only in `docs/reference/network_poll_requests.c.txt`;
the shipped game has no C implementation of this helper. The remaining pump,
network lifecycle and score wrappers still use C.

The helper occupies 246 bytes. Whole-program size falls from 61,376 to 61,360,
recovering 16 flash bytes and leaving 80 free. The C pump is now 2,472 bytes.
The default remains 56 RAM tiles, 2,128 fixed SRAM bytes and 176 stack bytes.
Appended sample audio and SD score sectors are unchanged; shared kernel and
firmware are untouched.

`tools/check_net_poll_requests_assembly.py` passes 16,384 AVR comparisons against
the C notes. It compares guarded full network state, request arguments, ordered
callback-time state snapshots and the zero register. It covers supported and
unrelated phases, pending replies, in-flight TX, accepted/rejected requests,
seat toggling, timestamp changes, and callbacks that clobber caller registers or
change phase/serial/request state. Synthetic callback transitions can chain all
five request blocks in one call. Worst reference timing falls from 1,013 to
968 cycles, including synthetic callback work.

All 9,220 video fields pass with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends verify all 56
slots. Worst preparation is 79,235 cycles and composition is 100,954.
Actual attract play, SPI sample loading, synthesized fallback and the offline
build pass. Peak stack remains 150 bytes, leaving 26 untouched. Paired play
matches 138 completed states at 178 steps per peer, including late join,
both-seat re-entry, prediction isolation and BACK/QUIT. It reports zero UART
errors and a maximum two-cycle scanline deviation.

Runtime results and archived evidence are recorded in
`default/native/iteration244-verification.json` and
`default/native/iteration244-build114`. This is local build 114; published build
remains 106. Physical hardware has not been tested in this iteration.
