# Iteration 30: readable Mode 13 pockets

The previous one-tile corner pockets were too small to read at the native
192-pixel display width. The side pockets also repeated one symmetric tile,
which produced two dark notches with a wood seam between them rather than one
opening.

## Corner pockets

Each corner is now assembled from four background tiles. The 16x16 region
contains:

- a round black pocket well;
- a dark blue-grey leather liner;
- highlighted tan jaw pixels;
- rail and felt transitions that continue across tile boundaries.

The larger visual opening is intentionally wider than an 8x8 ball so the
pocket remains recognizable during gameplay.

## Side pockets

Top and bottom side pockets now use separate left and right tiles. Their dark
well and liner continue through the center boundary, producing one continuous
16-pixel mouth.

## Cost

The table gains 12 ROM tiles, or 384 bytes of flash data. There is no SRAM,
RAM-tile, sprite-slot, or per-frame CPU cost because the pockets remain static
background tiles.

The preview generator renders the updated art from the real indexed tile data
and exact 15-entry Mode 13 palette.
