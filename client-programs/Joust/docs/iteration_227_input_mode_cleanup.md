# Input adapter cleanup and mode predicate assembly, local build 97

The native controller mapper now places its pointer adapter and register core
in separate ELF sections. Shipping callers already use the register entry,
`JoustInput_MapWords`, so linker garbage collection removes the unused pointer
adapter, recovering 24 bytes. The core's instructions are unchanged. The
public pointer API remains available to other callers and tests; its explicit
jump adds three cycles when that adapter is used, outside the shipped game.

`tools/native_frontend_mode_avr.S` replaces `FrontendIsGameMode` with a 24-byte
leaf predicate, recovering another eight bytes. Modes 2, 3 and 5 return true;
all other byte values return false. The result is canonical and the high
return byte is cleared. An enum assertion guards the ABI, and the original C
predicate remains under `JOUST_C_FRONTEND_MODE_REFERENCE`.

The mode oracle checks all 256 input bytes against the retained C predicate,
including return registers, zero-register preservation and unchanged mode.
The controller regression passes 393,217 cases and the independent tick
regression passes 70,656 cases. No mapper policy or tick ordering changes.

| Measurement | Build 96 | Build 97 |
| --- | ---: | ---: |
| Program bytes | 60,674 | 60,642 |
| Free application flash | 766 | 798 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 155 | 155 |
| Minimum rendering guard | 110 | 110 |
| Worst preparation cycles | 78,645 | 78,645 |
| Worst compositor cycles | 100,018 | 100,023 |

This is a flash cleanup, with essentially unchanged compositor timing and no
overall stack improvement. No work is moved into later fields. Tile selection
retains its 240-byte minimum stack reserve; the rendering guard alone does
not justify adding another tile.

Sixteen SPI scenes and synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, image-hold failures, admission
mismatches or missed deadlines. Each audio path produces fifteen full-pool
images. The least full-pool lead before visible scanout is 45,578 cycles.
Independent capture requires 54 sprite cells, no background cells and every
slot 0..53.

The completion gate requires paired networking and SD persistence results for
the delivered ROM hash. It checks matching states, late join, prediction,
solo restart, BACK/QUIT/re-entry, authenticated scores, reset persistence and
the network/SD stack guard. It also verifies packaged flash bytes, unchanged
appended audio/score data, and unchanged shared kernel inputs. Completed
results are recorded in `default/native/iteration227-verification.json` with
evidence in `default/native/iteration227-build97/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested. Frontend UI, network internals,
initialization and the outer main loop still contain C.
