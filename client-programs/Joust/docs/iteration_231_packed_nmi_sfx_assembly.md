# Packed access, foreground NMI and voice servicing, local build 101

`tools/native_packed_code_avr.S` replaces the generic encoded flag reader and
writer. It selects fixed bit operations instead of variable shift loops, with
one normal AVR entry for each operation. Reads retain direction value 2 and
map encoded 3 to 255. Writes select input bits 0/7 for direction fields and
preserve every unrelated flag bit. The C implementations remain under
`JOUST_C_PACKED_CODE_REFERENCE`; fixed-field inline helpers and original-address
translation wrappers remain C. Read-only metadata is retained on the public
reader declaration. The packed offset now comes from the actual layout header
when generating the assembly ABI.

The accessor oracle checks all defined code bytes (types 1..7), all stored flag
bytes, all write values, all 32 physical slots, neighbor bits, RAM-edge canaries
and the AVR zero register. It includes the defined higher-type aliases to the
last direction field. Type zero has a negative shift in the C reference and
is outside this encoded API. Eight profiles pass 516,096 cases. Isolated
maximum read time falls from 65 to 36 cycles; maximum write time from 95 to 37.

`tools/native_nmi_sfx_avr.S` replaces foreground `NmiProcessNormalGame` and the
sample-enabled voice lifetime routine. NMI stores the input image first,
services voice 1 then voice 0 when demo mode permits, samples both fire edges,
then advances the timer with its original carry behavior. Fire release still
delays the current sample for one service when it differs from the previous
sample. These are ordinary foreground routines; video/audio interrupt code is
unchanged.

Voice servicing preserves available/new/invalid state handling, index clamping,
timer wrap, duration reload, cursor wrap/end and volume clearing. A clamped
existing index remains unchanged in memory until its original terminal path.
The routine has no saved-register context. The original duration and step-count
tables remain single flash copies with assembly-visible names. C fallback
routines remain under `JOUST_C_NMI_REFERENCE` and
`JOUST_C_SFX_VOICE_REFERENCE`. The sample-disabled build retains its C path.
The default binary uses the new assembly servicing with both SPI samples and
its runtime synthesized-audio fallback.

The service oracle uses the real platform C source, the production LTO flags
and generic callable reference entries. Eight profiles compare raw fire,
last/current byte combinations, every timer word, every voice state/timer and
state/cursor pair on both channels. They check demo gating, timer carry,
unchanged input, neighboring memory and the zero register: 524,288 cases pass.
The isolated NMI maximum is 220 versus 255 cycles for C; voice maximum is
78 versus 81. These include fixture invocation overhead.

| Measurement | Build 100 | Build 101 |
| --- | ---: | ---: |
| Program bytes | 60,572 | 60,502 |
| Free application flash | 868 | 938 |
| Fixed SRAM including alignment | 2,102 | 2,102 |
| RAM tiles | 54 | 54 |
| Available stack | 266 | 266 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 111 | 111 |
| Worst preparation cycles | 78,636 | 78,595 |
| Worst compositor cycles | 100,019 | 100,010 |

Packed-access conversion saves 40 bytes in the complete intermediate build;
NMI/voice conversion recovers another 30. Final reader/writer bodies are 60/70
bytes; NMI/voice bodies are 128/138. Overall rendering stack remains unchanged,
and automatic tile selection keeps its 240-byte reserve. No work is moved
between ticks. No additional RAM tile is justified by this pass.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, retained-image failures, admission
mismatches or missed deadlines. Both audio paths produce fifteen full 54-tile
images. Minimum full-pool lead before scanout is 45,599 cycles. Independent
capture requires 54 sprite cells, no background cells, and every slot 0..53.
Ten-bird deferral remains at 8–10 admitted birds, with 318 of 397 images partial.
The optional sample-disabled profile also compiles successfully; its C fallback
remains linked. That profile is a compile check, separate from the delivered ROM.

The completion gate requires paired networking and SD persistence results for
the delivered ROM hash. It checks matching states, late join, prediction, solo
restart, both-seat menus/re-entry, authenticated scores, packaged flash bytes,
unchanged appended audio/score sectors and shared kernel hashes. The private
generated offset headers gain the additional foreground-service fields.
Results are recorded in `default/native/iteration231-verification.json`, with
evidence in `default/native/iteration231-build101/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested. SFX scheduling, network
transactions, frontend UI, prediction orchestration, initialization, and the
outer main loop still contain C.
