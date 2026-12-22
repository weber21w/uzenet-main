# Local build 111: network checksum batching in assembly

`tools/native_net_hash_avr.S` implements the checksum-batch body formerly
inlined in `JoustNet_Pump`. The pump retains its existing hash-phase/idle guard
and scheduling position. Each call hashes at most 16 game-RAM bytes, exactly
as before. No work is deferred to a different frame or added to the game tick.

The helper preserves unsigned 16-bit sum overflow, cursor progression, the
single carry-byte contribution at end of RAM, and the checksum request. The
completed batch is stored before carry/request callbacks. A checksum request
restores the original `serial.started` timestamp even if the request fails,
so retries do not reset its timeout. The normal batch path saves no registers;
only a terminal request saves two registers to retain the timestamp.

The existing six-byte C request adapter is exposed as `JoustNet_Request` for
ordinary-ABI calls from assembly. Its packet construction and submission body
are unchanged. Compile-time checks bind check-phase/opcode constants to their
actual definitions. The C hash body remains available for host/reference tests
under `JOUST_C_NET_HASH_REFERENCE`. Packet decoding and the rest of the pump
remain C.

The helper occupies 168 flash bytes. Whole-program size falls from 61,338 to
61,266 bytes, recovering 72 and leaving 174 application flash bytes free. No
permanent RAM is added: 56 RAM tiles, 2,128 fixed SRAM bytes and the 176-byte
stack reserve are retained. Appended audio and SD score sectors are unchanged.

`tools/check_net_hash_assembly.py` runs 8,192 AVR comparisons against the
retained C body. It compares every network byte, guarded full game RAM, callback
arguments and callback-time checksum/cursor/timestamp snapshots. Cases include
partial and full batches, exact end-of-buffer boundaries, out-of-range cursors,
carry values, sum overflow, accepted/rejected requests and caller-register
clobbers. The worst reference case falls from 641 to 624 cycles. This includes
synthetic callback work; actual protocol checks are covered separately.

The video suite, synth full-pool fixture, actual-ROM attract/menu transitions,
SD/sample loading, synthesized fallback and an offline ROM build pass. The
paired test exercises real 64-step checksum boundaries, live prediction and
RAM/carry isolation, late join, both-seat re-entry and BACK/QUIT. Shared kernel
and firmware remain untouched.

All 9,220 final video fields pass with no source-pixel, sync, cadence,
image-hold or compositor-overrun failures. Both audio backends verify all
56 slots. Worst preparation is 79,232 cycles and composition is 100,954.
Peak stack remains 150 bytes, leaving 26 untouched. The paired test matches
138 completed states at 178 steps per peer, retains prediction isolation and
both-seat re-entry, and reports no UART errors. Both peers keep the same stack
margin; maximum scanline deviation is two cycles.

Evidence is recorded in `default/native/iteration241-verification.json` and
`default/native/iteration241-build111`. This is local build 111; published
build remains 106. Physical hardware has not been tested in this iteration.
