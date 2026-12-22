# Tick coordination in assembly, local build 96

`tools/native_tick_avr.S` replaces `joust_native_tick`. Local play retains
input/read-apply, score observation, Frame, then score observation again.
Online play retains the Playing check, input admission, replacement of pressed
edges, input mapping, Frame, normal-game NMI processing and network completion.
Stalled network inputs return without applying input or running game logic.
Offline builds retain their original input/Frame sequence without network or
score-observation calls.

Online admission allocates two output bytes plus saved Y, then releases all
four bytes before applying input or entering game logic. It uses the existing
mapper's newly exported private word entry, with zero high bytes, to obtain
InputState in r22..r25. Direct stores replace raw/mapped stack structs and the
non-null Platform_SetInput copy. Mapper instructions are unchanged; the new
entry is an alias into the existing body. Compile-time assertions validate
the four-byte InputState layout. C tick coordination remains under
`JOUST_C_TICK_REFERENCE`.

The AVR oracle extracts the original C tick and uses the independent portable
C mapper for its online reference. It compares all 65,536 online input pairs,
4,096 local/stalled/ready/mutation cases and 1,024 offline cases: 70,656 total.
The local path uses the real native read/apply assembly. Tests distinguish
local edge accumulation from online replacement, check both score observations,
Frame/NMI/Complete order, callback changes to buttons and state, caller-register
clobbers, zero-register preservation and exact traces/final state. All pass.
The isolated online fixture maximum is 752 cycles versus 813 for C; the
offline maximum is unchanged at 431 cycles.

The existing input-policy regression additionally passes 196,609 mapper and
196,608 read/apply cases, including null input, upper RESET bits, press
accumulation and zero-register preservation: 393,217 cases with zero errors.

| Measurement | Build 95 | Build 96 |
| --- | ---: | ---: |
| Program bytes | 60,584 | 60,674 |
| Free application flash | 856 | 766 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 110 | 110 |
| Worst preparation cycles | 78,709 | 78,645 |
| Worst compositor cycles | 100,017 | 100,018 |

This explicitly costs ninety flash bytes: the former C tick inlined network
input/completion logic, while assembly now calls those C routines separately.
It removes input structs from the online tick and improves complete worst
preparation by sixty-four cycles, but does not improve the overall measured
rendering stack maximum. Compositor timing is essentially unchanged. This is
principally progress toward assembly coordination, not a large optimization.
No work is amortized into later fields or permanent RAM added. Automatic tile
selection retains its 240-byte reserve and 54 tiles. Network internals,
frontend UI, initialization and the outer main loop still contain C.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, image-hold failures, admission
mismatches or missed deadlines. Both audio paths produce fifteen full-pool
images, finishing at least 45,575 cycles before visible scanout. Capture
independently requires 54 sprite cells, no background cells and every slot
0..53.

Paired networking passes 123 matching states, late join preserving progress,
prediction with unchanged shared state, solo wave-one restart, both-seat
BACK/QUIT/re-entry and authenticated score submissions. SD/reset persistence
and its 48-byte stack guard pass. The finalizer checks the delivered ROM hash,
packaged flash bytes, unchanged appended audio/score data and shared kernel
inputs. Actual results are in `default/native/iteration226-verification.json`,
with evidence in `default/native/iteration226-build96/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
