# Compositor-window coordination in assembly, local build 95

`tools/native_compositor_window_avr.S` replaces the foreground decision about
whether enough blanking time remains to start composition. It calls the
existing budget routine with planned work, the low seven tile-count bits,
and planned blits. It then queries vsync. A pending flag goes directly to the
fresh-boundary wait; otherwise it queries blank lines and waits only when
remaining lines are strictly less than needed. Exact fits still proceed.

One transient stack byte retains the computed need across callbacks. It is
released on every path, before any fresh-boundary wait. There is no
callee-saved register frame, persistent scratch, work cached for later fields,
or change to budget arithmetic. The C implementation remains under
`JOUST_C_COMPOSITOR_WINDOW_REFERENCE` and other C renderer/timing reference
configurations. Main tick/input/network orchestration and frontend UI still
contain C.

The AVR oracle extracts the former C decision and passes 135,168 cases. It
covers all 65,536 needed/remaining pairs with absent/present flags, then all
256 raw flag bytes at 0/1/254/255 budget edges. Inputs cover every 16-bit work
value and both states of the packed overflow bit. Callback stubs clobber
caller registers and mutate globals after argument capture; traces and final
state match exactly. Assertions independently verify budget-first order,
the short-circuited blank query, strict unsigned comparison, one budget query,
and zero-register preservation. Worst isolated fixture time is 340 cycles
versus 342 for C.

| Measurement | Build 94 | Build 95 |
| --- | ---: | ---: |
| Program bytes | 60,586 | 60,584 |
| Free application flash | 854 | 856 |
| Fixed SRAM including alignment | 2,103 | 2,103 |
| RAM tiles | 54 | 54 |
| Available stack | 265 | 265 |
| Peak rendering stack | 156 | 155 |
| Minimum rendering guard | 109 | 110 |
| Worst preparation cycles | 78,709 | 78,709 |
| Worst compositor cycles | 100,020 | 100,017 |

This is a small flash/stack improvement and assembly-conversion step;
overall worst timing is essentially unchanged. Full-pool tests finish at
least 45,320 cycles before visible scanout with both audio paths. Automatic
tile selection retains the 240-byte minimum stack reserve; no additional
tile is claimed.

Sixteen SPI scenes plus synth maxpool cover 7,620 fields with zero source/DAC
pixel differences, sync/cadence errors, image-hold failures, tile-admission
mismatches or missed deadlines. Both audio paths produce fifteen full-pool
images; capture independently requires 54 sprite cells, no background cells,
and every slot 0..53.

The finalizer requires matching-ROM paired networking, prediction, late join,
BACK/QUIT/re-entry, authenticated scores and SD/reset persistence. It verifies
packaged flash bytes, unchanged appended audio/score data and shared kernel
inputs. Actual results are in `default/native/iteration225-verification.json`,
with evidence in `default/native/iteration225-build95/`.

Local only; public remains build 59. Shared firmware and kernel implementation
were not edited. Hardware has not been tested.
