# Pass155: double-buffered sprite overlays

The pass154 crash was caused by dynamic sprite preparation mutating live
RAM-tile/hot-row state. Pass155 builds a complete frame into an inactive bank
and atomically publishes it only after it is complete.

The 24 physical RAM tiles are retained but split into 2 x 12 tile banks. A
16x16 sprite under 0..7 fine X/Y can touch at most nine source cells. Hot-row
descriptors and compact override streams are double-buffered in parallel.

The 464-byte edge cache was removed to pay for the second descriptor bank. The
scanline setup loads tile0/tile1 first pixels directly from their staged pointers
with ROM and RAM paths balanced at 18 cycles total; the pre-render wait falls
from 33 to 27 so first-pixel phase remains unchanged.

For this static track diagnostic, row-head tile IDs are read from the compiled
track map in flash rather than SPI RAM. Therefore the moving sprite's foreground
preparation cannot collide with the visible scanline SPI stream.
