# Local build 113: network transport helpers in assembly

`tools/native_net_transport_avr.S` implements `JoustNet_Request`,
`JoustNet_SendRequest` and `JoustNet_Fail`. The game no longer contains C bodies
for these functions. Their behavioral reference is stored in
`docs/reference/network_transport.c.txt`, outside the ROM source list. The
comparison tool compiles this note only into its temporary test executable.
The remaining network pump and lifecycle/score wrappers still use C.

Request submission writes the opcode before calling `um_request`. A rejected
request preserves its callback's resulting phase/deadline. Accepted requests
store the requested phase, read VSYNC time, multiply by 17 with 16-bit wrap,
then store the deadline. Failure first shuts flow off, then reads the current
score flags. Score-only failure disables UART, releases PA7 without a pull-up,
returns to OFF, and updates the online-score error metadata when appropriate.
Gameplay failure enters ERROR. Callback-visible store order is retained.

The three helpers occupy 6, 56 and 68 bytes. Whole-program flash grows from
61,362 to 61,376 bytes, leaving 64 free. There is no persistent RAM increase:
56 RAM tiles, 2,128 fixed SRAM bytes and 176 stack bytes remain. Appended sample
audio and SD score sectors are unchanged. Shared kernel and firmware are untouched.

`tools/check_net_transport_assembly.py` passes 8,192 AVR comparisons against the
C notes. It checks complete network state, guarded packet/workspace storage,
return values, zero register, callback order and arguments, and UART/PA7 DDR/PORT
registers. Callback stubs clobber caller registers and sometimes mutate score
flags/frontend mode. Rejected and accepted requests, both request buffer forms,
all score-only cleanup branches and deadline rollover are exercised. Both
implementations have the same worst reference cost, 1,200 cycles including
synthetic callbacks and identical test dispatch. Total measured cycles improve
by 5,460 across the comparison set; no work moves to another frame.

All 9,220 video fields pass with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends verify all 56
slots. Worst preparation is 79,235 cycles and composition is 100,947.
Actual attract play, SPI sample loading, synthesized fallback and the offline
build pass. Peak stack remains 150 bytes, leaving 26 untouched. Paired play
matches 138 completed states at 178 steps per peer, with late join, both-seat
re-entry, prediction isolation and BACK/QUIT passing. UART errors are zero and
maximum scanline deviation is two cycles.

Runtime results and archived evidence are recorded in
`default/native/iteration243-verification.json` and
`default/native/iteration243-build113`. This is local build 113; published build
remains 106. Physical hardware has not been tested in this iteration.
