# Network state queries in assembly, local build 98

`tools/native_net_queries_avr.S` replaces `JoustNet_Playing` and
`JoustNet_Phase`. Both are leaf functions with no saved registers, local stack,
or state writes. Playing preserves the gameplay, join, naming and queued-score
phases, including the exclusion of error and score-only send states. Phase
preserves the room-to-waiting translation whenever serial pending or length is
nonzero. Unknown raw phase bytes retain the original behavior.

The existing 57-byte network state has linker visibility so assembly can read
its fields directly; it is not copied or expanded. A private header supplies
offsets and phase constants. Compile-time assertions check every consumed
offset, state size, phase value and score-only bit against the actual C
definitions. Original C implementations remain under
`JOUST_C_NET_QUERIES_REFERENCE`. The public declarations mark these two queries
pure, preserving their read-only contract for C optimization.

The AVR oracle extracts the retained C state definition and query bodies. It
compares all 65,536 phase/score-flag pairs, all 65,536 pending/length pairs at
ROOM, and all 256 raw phases with four idle/busy combinations: 132,096 cases.
It checks every state byte for writes, preserves the zero register and checks
canonical bool/high return bytes. All pass. Including the common invocation
wrapper, the maximum measured query is 54 cycles versus 58 for the C fixture.

| Measurement | Build 97 | Build 98 |
| --- | ---: | ---: |
| Program bytes | 60,642 | 60,660 |
| Free application flash | 798 | 780 |
| Fixed SRAM including alignment | 2,103 | 2,102 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 266 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 110 | 111 |
| Worst preparation cycles | 78,645 | 78,636 |
| Worst compositor cycles | 100,023 | 100,019 |

The query routines themselves shrink by ten bytes, but changed call boundaries
and generated code in callers bring the complete program cost to eighteen
additional bytes. Overall worst timing and rendering stack are essentially
unchanged; this is modest progress toward assembly, not a large performance
gain. The one-byte SRAM difference comes from layout/alignment, not compressed
network state. Tile selection retains the 240-byte minimum stack reserve and
54 tiles. No work is deferred into later fields to make a tick appear cheaper.

Sixteen SPI scenes and synth maxpool cover 7,620 fields. The networking profile
allows its existing deliberate bird deferral: ten-bird stress admits 8–10
birds, with 318 of 397 images partial, exactly as build 97. Source/DAC pixels,
sync/cadence, image retention, tile admission and deadlines are checked. Each
audio path produces fifteen complete 54-tile images; minimum full-pool lead
before scanout is 45,320 cycles. Independent capture requires 54 sprite cells,
no background cells, and every slot 0..53.

The completion gate requires paired network and SD results matching the
delivered ROM hash, and verifies packaged flash bytes, unchanged appended
audio/score sectors, and shared kernel hashes. Results are recorded in
`default/native/iteration228-verification.json`, with evidence in
`default/native/iteration228-build98/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested. Network transaction handling,
frontend UI, initialization and the outer main loop still contain C.
