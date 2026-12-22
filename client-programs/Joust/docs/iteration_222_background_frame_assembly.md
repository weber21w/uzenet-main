# Compact background frames in assembly, local build 92

`tools/native_view_background_frame_avr.S` replaces both native background
entry adapters. The static tile walker and message walker read only the tile
sink at offset 0 and context at offset 4. Background adapters now allocate
that six-byte prefix, with the unused two-byte gap zeroed. World sprite frames
remain thirteen bytes, and portable/reference adapters retain the full frame.
The prefix is private to these verified native assembly consumers; it is not
a smaller replacement for arbitrary `JoustViewFrame` APIs.

The adapters save only Y, initialize the prefix, call the existing static
walker and restore the stack atomically with interrupts handled as in the
other assembly dispatchers. A globally visible six-byte flash pointer triplet
replaces the static walker's former local metadata. There is no persistent
RAM or work deferred to later fields.

Native background drawing never consumes the span callback. The game now
calls the tile-only entry point, removing the unused span callback address
from its arguments. Linker garbage collection consequently removes the
40-byte `JoustPutBackgroundSpan` routine. Its source and portable/reference
behavior remain available. The initial adapter conversion cost fourteen
flash bytes; removing the unused callback and argument setup produces a net
thirty-byte saving.

The AVR oracle extracts the former full-frame C entry adapters and clear
routine. It runs both entries through the real static, bridge, spawn/lava and
message assembly, comparing full callback traces and checking exact six-byte
prefix initialization. Tests cover all seed bytes, null sinks/contexts,
null/non-null unused span callbacks, callback changes to later gameplay/text
state, caller-register clobbers, zero-register preservation and sampled RAM
checksums. There are 8,192 production cases plus 8,192 cases with canaries
immediately around the compact frame. Every case passes and both guards stay
intact. World sprite layout is unchanged.

| Measurement | Build 91 | Build 92 |
| --- | ---: | ---: |
| Program bytes | 60,622 | 60,592 |
| Free application flash | 818 | 848 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 178 | 156 |
| Minimum rendering guard | 87 | 109 |
| Worst preparation cycles | 78,878 | 78,883 |
| Worst compositor cycles | 100,021 | 100,017 |

The complete-path stack reduction is twenty-two bytes, beyond the seven-byte
local-frame reduction. Overall worst timing is essentially unchanged. The
full-pool tests finish at least 45,320 cycles before scanout with both audio
paths. Automatic RAM selection still requires a 240-byte stack reserve;
there is no claim of another RAM tile or a lower required reserve. Frontend
UI and frame orchestration still contain C.

Sixteen SPI scenes and synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, image-hold failures, tile-admission
mismatches or missed compositor deadlines. Both audio paths produce fifteen
full-pool images; capture independently requires 54 sprite cells, no
background cells, and every slot 0..53.

The finalizer requires matching-ROM paired networking, late join, prediction,
BACK/QUIT/re-entry, authenticated scores and SD/reset persistence. It checks
packaged flash, unchanged appended audio/score data, shared kernel inputs,
metadata size and removal of the unused span routine. Actual results are in
`default/native/iteration222-verification.json`, with evidence in
`default/native/iteration222-build92/`. Final runtime evidence uses
`/tmp/joust92-final-*`; earlier intermediate-binary results are not used.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
