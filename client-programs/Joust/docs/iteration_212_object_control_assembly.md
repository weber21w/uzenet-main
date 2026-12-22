# Renderer planning/replay control in assembly, local build 82

Seven renderer control routines now live in
`tools/native_object_control_avr.S`: `JoustStreamCell`, `JoustSpriteRoom`,
`JoustObjectPlanReset`, `JoustPlanObjects`, `ProcessSprites`, `JoustDrawRoom` and
`JoustBorrowWorkspace`. They use the ordinary AVR ABI, add no persistent
scratch, and allocate no register-save/local frames of their own. Called
traversal, preview, pixel and background routines still use their normal stack.
The old C implementations remain behind `JOUST_C_OBJECT_CONTROL_REFERENCE`.

Planning-mode cells call the bitmap marker and accumulate its byte-wrapped
quadrant count. Replay-mode cells tail-call the existing blitter. Room checks
retain the exact twelve-line boundary, the stop bit, the 254-cell sentinel and
wrapping rejection counters. Reset reserves the last five tile slots for title,
menus and transfer phases, while game and attract mode retain the full pool.
Plan preparation seeds scenery, masks the background count, computes its work,
builds the saved preview and checks the transfer phase afterward. Bird admission
bits publish after traversal. Replay clears blit/index counters and advances
rotation only after traversal; title fields still rotate without drawing birds.
Workspace borrowing detaches tail references before returning the aliased
buffer, preserving pixel contents and the exact reservation lifetime.

`JoustBlankLinesRemaining` remains C, exported for the assembly room check.
`JoustView_VisitNativeCommands` is a narrow C traversal entry whose room
callback is explicitly non-null: both native passes already supply one. This
preserves an optimization previously inferred from C call sites, avoiding an
unused generic traversal branch when assembly supplies the arguments. Generic
visitor entry points keep their original nullable callback behavior. Object
selection and semantic sprite traversal remain C; this pass does not claim a
fully assembly renderer.

The AVR oracle checks **290,816 cases**, split equally between online/offline
profiles. It covers all frontend/transfer bytes, stream phase and accumulator
bytes, the exact room/cell boundaries and counter wrap, high-bit background
count masking, callback/data pointer arguments, phase changes during preview,
rotation changes during replay, all workspace-limit bytes and full-VRAM buffer
patterns. Workspace pixels, guards and the zero register are preserved. A
compile-time assertion checks the frontend/transfer enum values used by the
assembly against the actual headers.

| Measurement | Build 81 | Build 82 |
| --- | ---: | ---: |
| Program bytes | 61,104 | 61,122 |
| Free application flash | 336 | 318 |
| Fixed SRAM including alignment | 2,102 | 2,103 |
| RAM tile slots | 54 | 54 |
| Available stack | 266 | 265 |
| Peak rendering stack | 208 | 208 |
| Minimum untouched rendering guard | 58 | 57 |
| Worst complete preparation pass, cycles | 88,033 | 88,004 |
| Worst compositor pass, cycles | 109,435 | 109,374 |

The gain is modest. The native entry points cost eighteen additional flash
bytes, and linked data ordering introduces one alignment byte; the sizes of
the persistent state objects themselves are unchanged. No extra RAM tile is
claimed. There is no one-time preparation cost shifted to another field.

All sixteen production-ROM video scenarios pass 6,820 fields. Another 800-field
synth run brings this pass to 7,620 fields, with zero source/DAC mismatches,
deadline overruns, sync/cadence errors, image-hold failures or tile-admission
mismatches. Both audio backends complete fifteen full-pool images, and their
captured source footprints independently require 54 distinct sprite cells,
zero background patches and references to every slot 0..53. SPI full-pool
composition peaks at 84,338 cycles with at least 35,444 cycles before visible
scanout; synth peaks at 84,340 with at least 35,469 cycles. Hardware has not
been tested.

The SD score test passes ranking, initials, both seats, isolated difficulty
tables, all-button dismissal and real-reset persistence, with its 48-byte
watched guard intact. It preserves EEPROM, neighboring sectors and the audio/
program prefix.

The paired test passes 123 matching states across 163 steps per peer, with
late join preserving host progress and completing its transfer in 88 fields.
Both seats pass BACK/QUIT, mapped names and re-entry. Solo death restarts wave
one, prediction leaves shared state unchanged, and authenticated scores pass.
Mixed audio has zero UART errors, at most two cycles of line deviation, and an
intact 48-byte watched live-game guard.

The private kernel, pixel compositors and shared firmware are unchanged.
Build 82 is local v1 development; public build 59 remains unchanged. The normal
automatic make output is `default/JOUST78.UZE`, including concatenated audio and
four score sectors. Evidence is under `default/native/iteration212-build82/`
and `default/native/iteration212-verification.json`.

ROM SHA-256:
`2d0ba31b9934612eea2604dff1303e92cb3353ad3c6086c6201a212b8ffae688`.
