# Static tile traversal in assembly, local build 91

`tools/native_view_static_avr.S` replaces the native static tile walker and
its final patch/message dispatch. It visits seven platform records, skips
transparent platform cells, writes all sixty base cells (including zero),
then calls the existing patch and message assembly paths. Generated graphics
tables remain unchanged. A six-byte flash pointer triplet passes those tables
through the C adapter. Background frame setup, frontend UI and frame
orchestration still contain C; the complete renderer is not yet assembly.

Platform presence is snapshotted once, matching C. Shake-state gates remain
live per platform after preceding callbacks, including the high-bit mask and
the shared routine for platforms five and six. Platform order, row-major cell
order, original tile IDs and patch-before-message order are preserved.

The shared tile adapter clips to the API's 20x24 tile bounds, accepts row 23,
and reloads the current sink/context from the frame on every emission. It
tail-calls the sink or returns for a clipped/null-sink tile. Eighteen registers
are saved by the walker; there is no local array, persistent scratch, or work
deferred to a later field. Compile-time assertions validate the frame fields
and tile bounds. The C implementation remains in portable builds and under
`JOUST_C_VIEW_STATIC_REFERENCE`.

The AVR oracle extracts the original C walker and clipped tile emitter. Its
eight executable shards cover all 65,536 presence/state byte pairs, then
4,096 mutation/null-sink modes: 69,632 cases total. Each shake source sees
every raw byte. Tests distinguish snapshotted presence from live shake state,
transparent platforms from opaque zero base cells, changing sink/context,
exact callback order and full frame parity. Mock patch output exercises
row 23 and clipped X/Y edges; mock message dispatch verifies the final order.
Those downstream walkers have their own prior full-C parity tests. Callbacks
clobber caller registers, the zero register remains clear, and sampled full
gameplay RAM comparisons match. All cases pass. The isolated worst fixture
time, including mutation callbacks, is 21,509 cycles versus 22,158 for C.

| Measurement | Build 90 | Build 91 |
| --- | ---: | ---: |
| Program bytes | 60,606 | 60,622 |
| Free application flash | 834 | 818 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 185 | 178 |
| Minimum rendering guard | 80 | 87 |
| Worst preparation cycles | 78,866 | 78,878 |
| Worst compositor cycles | 100,007 | 100,021 |

This pass improves measured peak rendering stack by seven bytes at a 16-byte
flash cost. Overall worst timing is essentially unchanged, slightly higher
in this suite; it does not claim a universal preparation/compositor speedup.
The full-pool test finishes at least 45,299 cycles before visible scanout with
both audio paths. Automatic RAM selection retains its 240-byte minimum stack
reserve; no additional RAM tile is claimed.

Sixteen SPI scenes plus synth maxpool cover 7,620 video fields. Independent
source reconstruction and actual DAC comparison find zero pixel errors; sync,
cadence, image holding, tile admission and deadlines pass. Both audio paths
reach the full 54-tile pool; capture independently needs 54 sprite cells,
no background cells, and references every slot 0..53.

The finalizer requires matching-ROM paired networking, prediction, late join,
BACK/QUIT/re-entry, authenticated scores and SD/reset score persistence. It
also checks packaged flash bytes, unchanged appended audio/score data and
unchanged shared kernel inputs. Actual results are in
`default/native/iteration221-verification.json`, with evidence in
`default/native/iteration221-build91/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
