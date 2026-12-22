# Confirmed network inputs in registers, local build 99

`tools/native_net_inputs_avr.S` adds a private `JoustNet_ReadInputs` entry for
the assembly tick. It calls the network pump exactly once, then accepts inputs
only when the resulting phase is RUN and serial pending/length are both zero.
It reads the two confirmed bytes, changes phase to STEP and returns success.
The bool is in r24; accepted P0/P1 bytes are in r18/r20. Failure returns zero
without applying input or changing phase. No incoming registers are needed:
the original public API ignored its local-input argument.

The online tick consumes those registers directly. It no longer allocates two
output bytes or saves Y to address them. The old C admission routine saved
another four pointer-register bytes around Pump; the private entry needs no
such context. Together these remove eight bytes of live context around that
call, excluding return addresses. No permanent RAM is added or removed.
The existing pointer-based `JoustNet_Inputs` C API remains unchanged for other
callers and reference testing, and is garbage-collected from the shipping ROM.

Private offsets for the two received bytes and RUN/STEP values are checked
against the actual C network state and enums at build time. Pump may clobber
every caller register; the private routine reads its final state after the
call. The accepted bytes are valid only on success. Pressed-edge replacement,
button stores, input mapping and Frame/NMI/Complete order stay unchanged.

The admission oracle extracts the original C API and real network state
definition. It checks all 65,536 input pairs, all 65,536 pending/length pairs,
and 2,048 raw-phase/pump-mutation combinations: 133,120 cases. It verifies
canonical bool, zero-register preservation, exactly one Pump call, full final
network state and pointer-output canaries. Pump deliberately clobbers caller
registers and can make the state ready, busy or different from entry. All pass.
The fixture, including register capture, measures a maximum of 104 cycles
versus 130 for C; these are isolated admission timings, not whole network ticks.

The tick oracle additionally passes 70,656 cases, including both online and
offline builds, every online input pair, callback mutations, real native local
input mapping, exact event order and final state. It now links the real native
admission routine with a controlled pump and compares network state as well.
Its reference retains the original pointer-based tick sequence and independent
portable input mapper.

| Measurement | Build 98 | Build 99 |
| --- | ---: | ---: |
| Program bytes | 60,660 | 60,594 |
| Free application flash | 780 | 846 |
| Fixed SRAM including alignment | 2,102 | 2,102 |
| RAM tiles | 54 | 54 |
| Available stack | 266 | 266 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 111 | 111 |
| Worst preparation cycles | 78,636 | 78,636 |
| Worst compositor cycles | 100,019 | 100,019 |

The shipped tick is 100 bytes and the admission entry 46 bytes. The complete
program recovers 66 flash bytes. The video suite's worst cases are unchanged;
its controlled scenes do not measure the full online pump's worst-case cost.
No work is amortized into later fields. Tile selection retains its 240-byte
minimum stack reserve and 54 tiles; reduced transient online context alone
does not justify another RAM tile.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields. Both audio paths
produce fifteen complete 54-tile images; the minimum full-pool lead before
scanout is 45,320 cycles. Independent capture requires 54 sprite cells, no
background cells, and every slot 0..53. The existing deferred-bird networking
profile is unchanged: ten-bird stress admits 8–10 birds, with 318 of 397 images
partial. Source/DAC pixels, sync/cadence, retained images, exact admission and
compositor deadlines are checked.

The completion gate requires paired networking and SD persistence results for
the delivered ROM hash. It verifies matching states, late join, prediction,
solo restart, both-seat menus/re-entry, authenticated scores, packaged flash
bytes, unchanged appended audio/score sectors and shared kernel hashes.
Results are recorded in `default/native/iteration229-verification.json`, with
evidence in `default/native/iteration229-build99/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested. Network transaction handling,
frontend UI, initialization and the outer main loop still contain C.
