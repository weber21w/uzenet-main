# Pass 162 - aligned-X SPI pipeline fix

The horizontal scroll regression was in the scanline SPI pipeline, not in the
camera arithmetic or RAM-tile coordinate bookkeeping.

For fine X 1..7, tile0 is a partial prefix and tile1 is staged from its hot-row
pointer.  The renderer may launch tile2 at entry because there are several
prefix pixels before tile1's full-tile loop consumes the SPI result.

For fine X 0, pass152-pass161 used the same entry sequence.  It read tile1 from
SPDR and immediately launched tile2, but the aligned tile0 loop did not use the
read tile1 ID before its first `IN`; that `IN` returned tile2 and overwrote
tile1.  Consequently the aligned source sequence was effectively:

    tile0, tile2, tile3, ...

instead of:

    tile0, tile1, tile2, ...

That is why scrolling can look correct through the fine phases and then pop at
an 8-pixel boundary, and why the leftmost source column can be visibly out of
phase.

`rcproam_vm_render_scanline_hot` now uses `CPSE r8,r1` around the tile2 launch:
nonzero fine X launches tile2 immediately, while aligned X leaves tile1 in
SPDR for the aligned tile0 loop to consume.  Both paths take two clocks for the
CPSE/OUT slot.  Because this is one clock longer than pass161's unconditional
OUT, the shell pre-render wait is reduced from 27 to 26 clocks.  First-pixel
phase, line length, and six-clock pixel slots remain unchanged.

No sprite coordinates are restored or adjusted.  The single `ram_tiles[]` pool
and current-frame `ram_tiles_list[]` remain as in pass161.
