# Pass 16 - cached 16-bit rabbit mask rows

Pass 15 hardware reaches full-rate rendering with up to three rabbits; only the
four-rabbit case still trips the black-field overrun guard.  This pass keeps the
240x160 arena, 8-line HUD, sparse-column allocator, static-map foreground path,
and 36-tile RAM pool unchanged.  It targets the remaining per-rabbit CPU cost.

The generic masked compositor previously called `m18_mask_pixel()` while finding
opaque spans.  For a 16-pixel rabbit row this reread a PROGMEM mask byte for
nearly every pixel (and often once more at span boundaries), while also
repeating source X/Y transforms.  Across four 16x16 rabbits this can approach a
thousand tiny mask reads in a worst-case frame.

`M18_MASK16_ROW_CACHE=1` adds a generic <=16-pixel mask fast path used by this
build.  Each rabbit source row now:

1. resolves source Y once,
2. reads its two mask bytes from PROGMEM exactly once,
3. walks the 16 mask bits in registers, shifting right normally or left when
   horizontally flipped, and
4. emits the same contiguous opaque pixel spans as the old path.

No extra SRAM buffer is added and the RAM-tile/background model is unchanged.
The fallback per-pixel mask path remains available for other sprite widths or
mask strides.

`tests/validate_mode18_pass16.py` exhaustively checks every generated rabbit
mask row, both horizontal orientations, and every possible horizontal clipping
window against the original per-pixel semantics.
