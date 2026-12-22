# View preparation control in assembly, local build 93

`tools/native_prepare_view_avr.S` replaces `joust_native_build_view` and
`JoustSeedBackground` in the native direct-object renderer. It clears the
cell count, overflow, admitted-bird word, planned work/blits, three rejection
counters and complete occupancy bitmap before resetting the object plan.
Only then does it inspect the current mode and plan objects for game, pause
or attract play. Title/UI modes still perform the reset before returning.
Compile-time checks tie the mode constants to the frontend enum.

Background seeding calls patch visitation with the tile marker and null
context, then tail-calls shake visitation with the shake marker and null
context. Callback pointer units and argument initialization are unchanged,
including reloading arguments after the first callback clobbers registers.
Neither entry saves registers, allocates a local frame, adds persistent
scratch or moves work into later fields. The C implementations remain under
`JOUST_C_PREPARE_VIEW_REFERENCE` and outside direct-object builds.

The AVR oracle extracts the C routines from source. For each of 176-, 184-
and 224-line profiles it tests all 65,536 initial/post-reset mode byte pairs,
plus 256 seed-dispatch cases. All 197,376 cases pass. The reset stub verifies
that counters and the complete bitmap are already zero, preserves bitmap
guards, changes the mode and writes plan state before returning. This checks
that mode selection occurs after reset. Tests also compare exact final state,
callback order and arguments, caller-register clobbers and zero-register
preservation. Bitmap sizes are 55/58/70 bytes. At the production 184 lines,
the worst isolated fixture is 1,318 cycles versus 1,447 for C.

| Measurement | Build 92 | Build 93 |
| --- | ---: | ---: |
| Program bytes | 60,592 | 60,592 |
| Free application flash | 848 | 848 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 156 | 156 |
| Minimum rendering guard | 109 | 109 |
| Worst preparation cycles | 78,883 | 78,727 |
| Worst compositor cycles | 100,017 | 100,017 |

Worst complete preparation improves by 156 cycles without increasing program
size or measured peak rendering stack. Every scene's preparation maximum
improves. Full-pool tests finish at least 45,562 cycles before visible scanout
with both audio paths. Automatic tile selection retains its 240-byte stack
reserve; no additional tile is claimed. Tick/input/network orchestration,
frontend UI and synchronization waits still contain C.

Sixteen SPI video scenes plus synth maxpool cover 7,620 fields with zero
source/DAC pixel errors, sync/cadence errors, image-hold failures, admission
mismatches or missed deadlines. Both audio paths produce fifteen full-pool
images; capture independently requires 54 sprite cells, no background cells,
and references every slot 0..53.

The finalizer requires matching-ROM paired networking, prediction, late join,
BACK/QUIT/re-entry, authenticated scores and SD/reset persistence. It verifies
packaged flash bytes, unchanged appended audio/score data and unchanged
shared kernel inputs. Actual results are in
`default/native/iteration223-verification.json`, with evidence in
`default/native/iteration223-build93/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
