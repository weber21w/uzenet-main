# Pass160 - block-oriented sprite compositor

Pass159's per-output-pixel branch tree regressed horizontal camera smoothness. Pass160 restores a block-oriented compositor while retaining Pass159's sparse hot-row builder. Background tiles are copied with avr-libc `memcpy_P`; fully opaque 8-pixel halves of the 16x16 sprite are copied as runs, with bit tests only for partially transparent halves. The visible scanline renderer and timing are unchanged.
