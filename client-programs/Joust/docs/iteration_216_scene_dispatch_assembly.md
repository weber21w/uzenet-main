# Native scene dispatch in assembly, local build 86

`tools/native_view_scene_avr.S` replaces the native C scene dispatcher. It
initializes a 13-byte frame on the stack and calls the existing standalone
assembly traversals: players, occupied enemies, alternating pterry/egg groups,
riderless birds, effects, then flames. The original rotation argument is kept
separately from the callback-visible frame, preserving group order even if a
callback changes that frame. There is no permanent scratch or deferred work.
The native entry retains its nonnull room-callback contract; generic portable
traversal remains C. The former native C entry is retained under
`JOUST_C_VIEW_SCENE_REFERENCE`.

The AVR dispatcher oracle exercises all 256 rotations with eight combinations
of callback mutations, null/non-null sink, and null/non-null context. All
2,048 cases match frame bytes and call order, with caller registers deliberately
clobbered. The zero register remains clear. Isolated worst time is 1,563 cycles
against 1,605 for the C equivalent. These include test callbacks, so production
field measurements are the performance evidence.

| Measurement | Build 85 | Build 86 |
| --- | ---: | ---: |
| Program bytes | 60,732 | 60,744 |
| Free application flash | 708 | 696 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 187 | 185 |
| Minimum rendering guard | 78 | 80 |
| Worst preparation cycles | 80,271 | 80,199 |
| Worst compositor cycles | 100,035 | 99,963 |

This is a small worst-case timing and stack improvement at a 12-byte flash
cost. Automatic tile selection still respects the 240-byte stack reserve.
No extra RAM tile is claimed. Background selection, frontend/UI, and frame
orchestration still contain C; the full renderer is not yet assembly.

The sixteen-scene SPI suite and synthesized-audio maxpool scene cover 7,620
fields. They pass independent source reconstruction, actual DAC comparison,
cadence, image holding, tile admission and compositor deadlines. Both audio
paths produce fifteen full-pool images; capture independently requires 54
sprite cells, no background patches, and references every slot 0..53.

The archive finalizer checks paired prediction/late join, solo restart,
BACK/QUIT/re-entry, authenticated scores and SD/reset score persistence before
recording success. It also verifies packaged flash bytes, the unchanged
appended audio/score tail, and that runtime tests use the delivered ROM hash.
See `default/native/iteration216-verification.json` for actual test results.

Local only; public remains build 59. Shared firmware and kernel source were
not edited. Hardware has not been tested.
