# Pass 169 - 36-tile phase-lock and fresh-VSync recovery

At camera (0,0), all four cars begin tile-aligned and their +/-1 motion remains phase
locked. Seven of every eight moving frames use 9 RAM tiles per car, for the full 36-tile
pool. Scrolling DOWN changes fine-Y relative to the cars and lowers several frame
footprints, explaining why the previous build could escape its flicker loop when the
camera moved.

The more serious feedback bug was stale VSync consumption. If ProcessSpritesCustom()
ran beyond the next frame boundary, the next WaitVsync() saw the already-set flag and
returned immediately, starting another single-buffer rebuild without a clean boundary.
Pass169 uses WaitFreshVsync(): clear any pending event, wait for a new one, then clear
it. An overrun therefore drops a frame and resynchronizes instead of cascading.

Sprite-cell collection is also cheaper. The list is emitted directly in row-major order
from row-local candidates, and row_start[] is temporarily reused to accelerate car-cell
lookup before BuildRamTileStreamSorted() overwrites it with final stream offsets. No
additional persistent SRAM is allocated.
