# Sprite candidate commands in assembly, local build 78

`tools/native_append_cells_avr.S` replaces `append_cells` in the native build.
It expands one semantic sprite or preview pose into candidate Mode 13 commands,
using the existing descriptor reader and coverage helper. The C implementation
remains under JOUST_C_RENDER_REFERENCE. `put_sprite` still handles compound
bird/rider/spawn-feet admission and rollback in C; scene traversal remains C.
This does not claim all rendering is assembly.

The assembly preserves byte coordinate/frame arithmetic, actor-bank versus
ordinary horizontal flip placement, the wrapped left-edge range 248..255,
vertical clipping, transparent-piece omission and coverage-before-capacity
ordering. Preview tile/direction/coordinates override the same fields and
retain the y-underflow clamp. Both ordinary and pause command limits apply.
Candidate writes and planned work survive a partial-capacity failure exactly
as before; the caller rolls back an entire object. Cost includes odd-x work,
tints and flame underlay. Odd-x arithmetic simplifies algebraically within the
same call; no preparation is cached or moved to another tick. The routine
preserves the AVR callee-saved registers and r1, uses no local scratch frame or
permanent SRAM, and saves eighteen registers across callbacks.

Generated sprite remap/work pointer tables now have visible global flash
symbols for assembly; their contents and production placement are unchanged.
The builder includes the new assembly in compilation and provenance. C layout
checks guard the nine-byte semantic sprite, five-byte preview and four-byte
hardware command layouts plus flip/flame/left-direction constants.

The AVR oracle extracts the retained C callback and passes 113,833 calls.
Its isolated maximum falls from 2,174 to 1,757 cycles. It tests all 65,536 byte
coordinate pairs across all four banks, every declared animation frame with
flips/tints and clipping/command-limit cases, all descriptor IDs, preview y
clamping and direction changes, empty/rounded dimensions and work wrap. It
compares the entire guarded command array, return count, planned cost, exact
coverage arguments/order/cost-at-call and frontend mode. Its coverage wrapper
calls the production assembly coverage helper and then deliberately clobbers
caller-saved registers. Production descriptors, remaps, work and partitions
are used. The standalone fixture replaces the custom title-tail placement
attribute with PROGMEM and asserts pointer-table flash addresses: its default
linker does not provide the game's flash-section placement. Earlier results
with data-space tables were discarded.

Eight real-ROM scenes pass 3,920 fields without source/DAC pixel mismatches,
sync errors, compositor overruns or cadence failures. Complete preparation
improves in every scene. The overall preparation maximum falls from 98,125 to
90,307 cycles (7,818 cycles, about 8%). Compositor maximum changes from 70,477
to 70,480 cycles, with no pixel-loop changes. Peak rendering stack use falls
from 182 to 172 bytes, growing the untouched guard from 80 to 90 bytes. There
is no heavier setup field amortized over later updates.

Program shrinks 148 bytes to 60,488, leaving 952 application bytes. Fixed SRAM
including alignment remains 2,234 bytes: 50 RAM tiles and 262 available stack
bytes (240 required). The full 187,904-byte ROM retains concatenated sample
audio and four score sectors. Shared firmware and original kernel inputs are
unchanged. Physical hardware has not been tested.

Controller GPIO passes 150 patterns at 338 cycles. Paired multiplayer passes
123 matching states over 163 steps per console, late join at step 40 with host
progress preserved and a 57-field transfer, both-seat BACK/QUIT and re-entry,
solo wave-one restart and isolated prediction. Mixed sample/synth audio has
zero UART errors, at most two cycles of line deviation and an intact 48-byte
watched stack guard. Runtime evidence uses the same full ROM hash. An earlier
oracle and paired run were interrupted by the session restart and were rerun
to completion; they are not counted as passing evidence.

See `default/native/iteration207-verification.json` and
`default/native/iteration207-build78` for final test and packaging evidence.
Local only; public remains build 59.
