# Pass 141: flash renderer frame-state fix

Pass140 reused frame-persistent registers inside `.Lrcp_render_spi_flash_240`:

- `r22` belongs to the Mode23-compatible row-state reload and must remain `2`.
- `r23` holds `RCPROAM_VM_VISIBLE_LINES` (`224`) for the outer frame loop.

Pass140 loaded `r22=64` for tile-address multiplication and `r23=30` for the tile loop. After the first scanline this corrupted row bookkeeping, and the outer `cp r20,r23` could terminate the frame at 30 lines.

Pass141 keeps the timing-identical algorithm but uses:

- `r18=64` for both row-address and tile-address multiplication (it was already loaded before the SPI command).
- `r19=30` for the inner tile loop.

No instruction count changes occur in the active six-clock pixel slots: `ldi r23,30` becomes `ldi r19,30`; `mul r17,r22` becomes `mul r17,r18`; `dec r23` becomes `dec r19`. The removed `ldi r22,64` before tile0 is replaced by no new instruction because `r18` already contains 64; this instruction was in the pre-render setup window, so the shell adds one `nop` there to preserve the first-pixel phase.
