# Platform-shake span traversal in assembly, local build 87

`tools/native_view_shake_avr.S` replaces native
`JoustView_VisitShakeSpans`. The four platforms retain their original order,
routine-state windows, high-bit masking, wrapped eight-bit coordinate
subtraction and exact +1/-1 shift filter. Each platform reads live state
after the previous callback; no gameplay state is cached across callbacks
or fields. The callback ABI and null-context behavior remain unchanged.
The original C implementation remains available in portable builds and under
`JOUST_C_VIEW_SHAKE_REFERENCE`.

A 32-byte flash table combines coordinate addresses, state slots, gates,
original coordinates and output spans. The function uses eight saved
registers and no local array or permanent scratch. Its linked body is 106
bytes, plus the table. Generated coordinate offsets already existed and
remain unchanged. Shared kernel and firmware sources were not edited.

The AVR oracle extracts the retained C function from source and compares
65,536 state/coordinate combinations, then 512 callback-mutation cases.
All 66,048 match exact spans and callback order. It covers high state bits,
wrapped coordinates, null/non-null contexts and caller-register clobbers;
the zero register stays clear. Worst isolated traversal falls from 955 to
578 cycles, including test callbacks.

| Measurement | Build 86 | Build 87 |
| --- | ---: | ---: |
| Program bytes | 60,744 | 60,700 |
| Free application flash | 696 | 740 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 185 | 185 |
| Minimum rendering guard | 80 | 80 |
| Worst preparation cycles | 80,199 | 79,862 |
| Worst compositor cycles | 99,963 | 99,970 |

Preparation improves in every gameplay scene. The compositor maximum is
seven cycles higher, so this pass does not claim an overall compositor
speedup. Full-pool completion remains comfortably before scanout. No work
is deferred to create a lighter later field, and no additional RAM tile
is claimed. Automatic selection keeps the 240-byte minimum stack reserve.

The sixteen-scene SPI suite and synth maxpool test cover 7,620 fields with
zero sync, cadence, image-hold, admission or deadline failures. Independent
source reconstruction and DAC comparison find zero pixel differences.
Both audio paths render fifteen full-pool images; the captured image
independently needs 54 sprite cells, zero background cells, and every slot
0..53. Background patch traversal, static tile selection, UI and frame
orchestration still contain C.

The finalizer requires paired late join, prediction, BACK/QUIT/re-entry,
authenticated score and SD/reset-persistence checks before recording
success. Actual results and ROM identity are in
`default/native/iteration217-verification.json`, with preserved evidence in
`default/native/iteration217-build87/`. Packaged flash and unchanged appended
audio/score data are verified. Hardware has not been tested.

Local only; public remains build 59.
