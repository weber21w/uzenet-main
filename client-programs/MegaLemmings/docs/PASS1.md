# Pass 1 architecture notes

## Why column-major collision?

The visual level must be row-major because the display restores 80 horizontal
pixels at a time. Creature physics has the opposite access pattern: it asks many
questions above/below one X or the adjacent X. Storing collision columns as 16
bytes means a creature can cache an entire 128-pixel vertical slice in one SPI
burst and perform all local Y tests from AVR stack memory.

This duplicates solidity information already implicit in the 4bpp bitmap, but
8 KB of SPI RAM buys much cheaper and simpler physics.

## Why 15 Hz physics?

Creature motion is tiny and discrete. A 15 Hz deterministic update is enough to
feel like classic Lemmings/Lix-style motion when drawn at 60 Hz, while reducing
SPI collision traffic by 4x. Animation frame counters still change with physics;
a later pass can interpolate purely visual effects if desired.

## SRAM discipline

The large persistent data stays in SPI RAM. Static AVR SRAM is dominated by the
existing 2560-byte display buffer plus 24 small creature records. World-build
row/column buffers are automatic locals used only during reset, so they do not
consume permanent SRAM.

## Terrain changes later

Destructive/building skills must update two representations:

- row-major 4bpp visual pixels
- column-major 1bpp solidity

Masks should batch changes so each affected visual row and collision column is
read/modified/written once instead of performing per-pixel SPI transactions.
The reserved steel map uses the same column-major layout as solidity.
