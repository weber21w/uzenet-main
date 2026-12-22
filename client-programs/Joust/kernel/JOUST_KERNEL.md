# Joust private kernel

This directory is an independent game-local kernel copy. It is not a symlink
or hard link to the shared Uzebox kernel. Native builds copy and transform its
video/mixer sources into `default/native/kernel`. Preserve this fork when
updating upstream sources. Original copyright and license notices are retained.

Build 64 replaces the stock controller polling with `joustControllers8.s`:

- Both ports are read in the same eight-clock loop.
- The stock minimum latch and clock delays are retained.
- Only two one-byte controller states remain. `ReadJoypad()` still returns
  a 16-bit value, with its high byte cleared.
- The four-button soft-reset chord is retained. Device-presence detection,
  SNES mouse support and later SNES buttons are omitted.
- The mapper converts the serial byte to the existing Joust/network layout.

The default layout is NES: first button confirms/flaps; second goes back and
also flaps during gameplay. These are B and Y on a SNES pad. Physical SNES
A/X/L/R are outside the first eight bits and are ignored. Directions, Start
and Select keep their roles.

These forked input sources participate in the native source-provenance hash.
Changes should pass controller GPIO/mapper, video and multiplayer checks.

## Rendering conversion, build 71

`videoMode13/joustTintCell.s` is the standalone spawn-tint / flame-underlay
pixel compositor. It replaces the native C pixel loop; the C version remains
as a reference for comparison tests. It preserves compressed flash row maps,
transparent ink 15, missing quadrant slots, horizontal flip, foreground-scenery
priority for underlays and y/x drawing order when destination slots alias.
Palette pair tables must keep their linker-enforced 256-byte alignment.

The native builder compiles this file directly from the private kernel and
includes it in source provenance. Shared Uzebox kernel and firmware sources
remain separate. ProcessSprites command orchestration and normal-row dispatch
still use C, and span pixel blits currently use inline AVR assembly. Those are
subsequent conversion boundaries; this is not yet a fully assembly renderer.

Evaluate conversions using the worst complete logic/preparation and compositor
fields, deadline overruns and stack guards. Avoid introducing a heavy setup tick
to amortize later ticks. Per-helper averages do not establish frame safety.
Unused stock kernel functions are already removed from the ROM by section
collection/LTO; source-only deletion does not automatically save flash or SRAM.

## Destination management, build 72

`videoMode13/joustSpriteSlots.s` now acquires/reuses destination RAM tiles and
commits freshly painted cells. Acquisition resets all four borrowed slot bytes,
checks the actual pool limit, calls the existing unrolled CopyTileToRam and
leaves VRAM unchanged. Commit runs after the pixel renderer and publishes only
fresh quadrants. The twenty-column stride, horizontal-wrap cell indices and
coverage mask semantics remain unchanged. There is no extra persistent state.

The CopyTileToRam call uses the regular AVR ABI: acquisition keeps persistent
state in saved registers, rather than relying on its caller-clobbered registers
remaining intact. Command iteration and normal-row dispatch still remain C
at that build.

## Normal cell rendering, build 73

`videoMode13/joustNormalCell.s` now owns compressed row lookup, bounds and
coverage skips, quadrant selection, destination addressing and pair blending
for ordinary sprites. The four direction/alignment span loops are standalone
assembly, specialized outside the byte loop. They retain transparent nibbles,
page-aligned palette conversion, missing slots and row drawing order, including
aliased destination tiles. There is no permanent scratch allocation or deferred
setup pass. Tint/underlay cells continue through `joustTintCell.s`.

The remaining ProcessSprites C function iterates commands, calculates the cell,
chooses the pixel renderer and calls acquisition/publication. The former C row
loop and inline spans remain available to reference/host builds, but native
ordinary pixel drawing uses the standalone assembly file. Both renderer and
destination helpers are included in source provenance.

## Command iteration, build 74

`videoMode13/joustProcessSprites.s` now implements ProcessSprites itself.
It clears the blit counter, updates the borrowed command index at each boundary,
calculates the wrapped destination cell, acquires slots, selects the ordinary
or tint/underlay renderer and commits fresh cells afterward. It preserves the
standard four-byte x/y/tile/flags layout, enforced by a C compile-time check.
All helpers use the standard AVR calling convention; the outer routine restores
its eleven saved registers. It allocates no permanent or local scratch buffer.

The sprite compositor's command loop, destination management and pixel drawing
are now standalone assembly. Scene preparation, command generation/admission
and other rendering interfaces still contain C. The former C compositor remains
available for reference/host builds. Whole-field worst timing and stack guards
continue to decide whether subsequent conversions are improvements.
