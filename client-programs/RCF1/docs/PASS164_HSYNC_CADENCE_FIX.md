# Pass 164 - HSync cadence fix and RAM-tile-list audit

Pass163 hardware still showed two symptoms:

- the 16x16 car was only partially visible even though at most nine RAM tiles
  are required;
- the final visible scanline was black for most of its width / synchronization
  remained visibly wrong.

## Cycle audit

The reference is pass151, the last hardware-proven ROM-only fine-scroll raster.
The current RAM-capable path preserves its first-pixel phase and 240 x six-cycle
pixel body, but the complete HSync-to-HSync path retained two extra clocks after
the pass155/pass162 changes.

The correction is deliberately outside active pixels:

    WAIT r19,25 - CENTER_ADJUSTMENT

becomes:

    WAIT r19,23 - CENTER_ADJUSTMENT

No ROM/RAM transition slot, SPI launch, fine-X phase, or sprite coordinate is
changed.  The final-frame HSync path is already cycle-equivalent: pass151's
`nop + rcall hsync_pulse` is four clocks and the current absolute
`call hsync_pulse` is also four clocks.

## RAM-tile list audit

The single-buffer compositor allocates the entire touched 2x2, 3x2, 2x3, or
3x3 source-cell rectangle in strict row-major order before publishing
`rcproam_vm_ram_tile_used`.  A 16x16 sprite therefore uses at most nine of the
default 24 entries.

The compact `[gap,index]` stream and hot-row initialization were modeled across
all fine-X phases and legal 2/3-column footprints.  Every allocated list entry
was reached in the expected source column; there is no capacity loss or skipped
bottom/right entry in the list builder.

This pass therefore fixes the proven scanline cadence defect first rather than
adding another RAM buffer or old-position restore mechanism.
