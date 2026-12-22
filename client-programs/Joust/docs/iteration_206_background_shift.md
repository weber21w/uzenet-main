# Platform-shake visitor in assembly, local build 77

`tools/native_background_shift_avr.S` replaces the native shake callback's
cell traversal, neighbor selection, RAM allocation/copy dispatch and pixel-shift
dispatch. The existing `JoustShiftTile` pixel loop remains unchanged. The C
callback remains available under JOUST_C_RENDER_REFERENCE. Background traversal,
sprite command generation and admission still contain C.

The visitor retains the standard AVR ABI and saves eight registers. Its native
contract is inclusive endpoints within columns 0..19 and a valid viewport row;
an adjacent empty span is a no-op. Positive shifts traverse right-to-left and
use the left neighbor's last byte; nonpositive shifts traverse left-to-right and
use the right neighbor's first byte, matching C. Screen edges use ROM tile zero.
Neighbor pointer and flags survive copying a destination ROM tile. The free
index increments before copying, VRAM publishes after copying and before the
pixel shifter. Existing RAM destinations reuse their tiles. No persistent RAM,
setup tick, deferred work or additional allocation is introduced.

The AVR oracle extracts the retained C callback from the current source and
compares 7,564 calls. These include every valid in-row span at rows 0, 1, 11 and
22 in both directions with four ROM/RAM patterns; every signed shift byte at
columns 0, 9 and 19; and adjacent empty spans. Both implementations call the
actual assembly pixel shifter with synthetic ROM pixels and aligned identity
palette tables. Copy/shift wrappers record the exact normalized argument and
call sequence, check allocation/publication order, and deliberately clobber
caller-saved registers. Full VRAM, RAM tiles, guards, free index and r1 match.
The isolated fixture's maximum falls from 44,188 to 43,823 cycles. Its copy
callback and identity palette are test fixtures, not a hardware speed estimate.

Eight real-ROM scenes pass 3,920 fields with zero source/DAC pixel mismatches,
sync errors, compositor overruns or cadence failures. This includes shaking
platforms in the hazards scene with production palette/copy routines. Overall
worst complete preparation remains 98,125 cycles; compositor maximum remains
70,477. The hazards scene's preparation maximum changes from 58,656 to 58,670
cycles and composition from 60,580 to 60,581, reflecting integrated timing;
there is no claimed improvement to the suite's overall worst field. Rendering
stack high-water remains 182 bytes with an 80-byte untouched guard.

Program shrinks 32 bytes to 60,636, leaving 804 application bytes. Fixed SRAM
including alignment remains 2,234 bytes, with 50 RAM tiles and 262 bytes of
available stack (240 required). The complete 187,904-byte ROM retains appended
audio and four score sectors. Shared firmware and original kernel files are
unchanged. Physical hardware has not been tested.

Controller polling passes 150 GPIO cases at 338 cycles. Paired multiplayer
passes 123 matching states over 163 steps per console, late join at step 40
with host progress preserved and a 57-field transfer, both-seat BACK/QUIT and
re-entry, solo wave-one restart and isolated prediction. Mixed sample/synth
audio has zero UART errors, at most two cycles of line deviation and an intact
48-byte watched stack guard. Controller, multiplayer and video evidence bind
to the same final ROM.

See `default/native/iteration206-verification.json` and
`default/native/iteration206-build77` for packaging, controller, multiplayer,
per-scene timing and oracle evidence. Local only; public remains build 59.
