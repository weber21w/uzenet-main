# Bridge patch traversal in assembly, local build 88

`tools/native_view_bridge_avr.S` emits the eight bridge background patches.
The C background visitor passes its existing generated flash pattern table;
graphics data and generation remain unchanged. Spawn-pad and lava patch
traversal, static tile selection, UI and frame orchestration still contain C.
The original bridge algorithm remains in portable builds and under
`JOUST_C_VIEW_BRIDGE_REFERENCE`.

The fixed eight-cell traversal is unrolled. It samples each bridge's source
byte once at the start of that side, preserving eight-bit step wrapping,
the invalid-step clamp, signed delta clamping, asymmetric edge patterns,
left-to-right callback order, context and exact graphics indices. The right
bridge source remains live after the left bridge's callbacks. Seven registers
are saved; there is no local array, persistent scratch or deferred work.

An AVR oracle extracts the retained C helper from source. It tests all
65,536 left/right byte pairs twice: with and without callbacks changing both
source bytes. All 131,072 cases match callback order, coordinates, table
indices and final source bytes. A deliberately unique flash table detects
index errors hidden by repeated real graphics. Caller registers are clobbered
and null contexts exercised; the zero register stays clear. Worst isolated
time, including mutation callbacks, is 905 cycles versus 1,014 for C.

| Measurement | Build 87 | Build 88 |
| --- | ---: | ---: |
| Program bytes | 60,700 | 60,890 |
| Free application flash | 740 | 550 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 185 | 185 |
| Minimum rendering guard | 80 | 80 |
| Worst preparation cycles | 79,862 | 79,826 |
| Worst compositor cycles | 99,970 | 99,996 |

This is principally assembly-conversion progress: the integrated preparation
gain is small and the measured compositor maximum is 26 cycles higher.
It costs 190 flash bytes. It does not claim an overall compositor speedup,
additional RAM tiles or improved peak stack use. Work is completed on the
same fields as before; there is no amortization into later light fields.
Automatic selection retains its 240-byte minimum stack reserve.

Sixteen SPI video scenes plus synth maxpool cover 7,620 fields. Independent
source reconstruction and actual DAC comparison pass with zero pixel errors;
sync, cadence, image holding, tile admission and compositor deadlines pass.
Both audio paths reach the full 54-tile pool; capture independently needs
54 sprite cells, no background cells, and references every slot 0..53.

The finalizer checks paired networking, late join, prediction, BACK/QUIT,
authenticated scores and SD/reset score persistence against the delivered ROM
hash. It also checks packaged flash bytes, unchanged appended audio/score
data and unchanged shared kernel inputs. Final results are in
`default/native/iteration218-verification.json`, with preserved evidence in
`default/native/iteration218-build88/`. Earlier experimental-loop test results
under `/tmp/joust88-video` are not evidence for the final binary; final runtime
results use `/tmp/joust88-final-*` and matching ROM hashes.

Local only; public remains build 59. Shared firmware and kernel source were
not edited. Hardware has not been tested.
