# Network step dispatch in assembly, local build 100

`tools/native_net_step_avr.S` replaces the private `complete_step` routine with
`JoustNet_CompleteStep`. Both normal completion and acknowledged score handling
use the new entry. Frame numbers divisible by 64 still initialize the hash
sums/cursor, select HASH, then sample the vsync clock and store the wrapping
16-bit `counter * 17` timestamp. Otherwise frontend modes whose low two bits
equal three still write the name-refresh sentinel and select NAME_NEXT; all
other modes select NEXT.

The hash boundary depends only on the frame's low six bits, so assembly omits
the unused high-byte load. Adjacent sum fields use a pointer walk, preserving
the untouched union byte between the sums and cursor. All hash setup remains
before GetVsyncCounter, and multiply cleanup restores the AVR zero register.
There is no local frame or saved-register context. The ordinary counter call
and its atomic sampling implementation are retained.

Private offsets and consumed enum values are checked against the actual C
network layout. The original routine remains under
`JOUST_C_NET_STEP_REFERENCE`. The runtime marker in JoustNet_Complete is
unchanged, and no hash, name or score work is postponed into later ticks.

The AVR oracle extracts the original C routine and state definition. It checks
every 16-bit frame at four representative mode patterns, every raw mode against
every frame low byte, and every 16-bit clock value at a hash boundary: 393,216
cases. It compares all network bytes and the phase, checks frame/mode remain
unchanged, checks the exact number of clock calls and validates hash setup from
inside that callback. The callback deliberately clobbers caller registers and
can mutate an unrelated network byte. All cases pass, including hash priority
over menu handling, timestamp overflow and zero-register preservation.

Including the common invocation/capture wrapper and clock fixture, the isolated
maximum is 127 cycles versus 130 for C. This does not measure the complete
network pump's worst-case cost.

| Measurement | Build 99 | Build 100 |
| --- | ---: | ---: |
| Program bytes | 60,594 | 60,572 |
| Free application flash | 846 | 868 |
| Fixed SRAM including alignment | 2,102 | 2,102 |
| RAM tiles | 54 | 54 |
| Available stack | 266 | 266 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 111 | 111 |
| Worst preparation cycles | 78,636 | 78,636 |
| Worst compositor cycles | 100,019 | 100,019 |

The new routine is 86 bytes versus 106 for the former C routine; the complete
program recovers 22 bytes including call layout. No permanent RAM is changed,
and the 240-byte minimum stack reserve still permits 54 tiles. The video
suite's worst cases and rendering stack maximum are unchanged.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, retained-image failures, admission
mismatches or missed deadlines. Both audio paths produce fifteen full 54-tile
images. Minimum full-pool lead before scanout is 45,320 cycles. Independent
capture requires 54 sprite cells, no background cells, and every slot 0..53.
The existing deferred-bird networking profile is unchanged: ten-bird stress
admits 8–10 birds, with 318 of 397 images partial.

The completion gate requires paired networking and SD persistence results for
the delivered ROM hash, including matching states across the hash boundaries,
late join, prediction, solo restart, both-seat menus/re-entry and authenticated
scores. It verifies packaged flash bytes, unchanged appended audio/score
sectors and shared kernel hashes. Results are recorded in
`default/native/iteration230-verification.json`, with evidence in
`default/native/iteration230-build100/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested. Network transaction handling,
frontend UI, initialization and the outer main loop still contain C.
