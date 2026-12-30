# Pass 37 - Build renderer hot-path optimization

Pass 37 targets CPU cost rather than adding another portal-traversal model.

The important change is that a Build sector now transforms each local wall vertex once into a small view-space cache.  Adjacent walls share those cached vertices.  Walls are inserted into 16 coarse depth lists in O(n), eliminating Pass 36's insertion sort.  The actual wall renderer receives the current sector floor/ceiling once and reads only the neighbor sector needed for a portal.

Several small precomputed tables remove repeated runtime interpretation:

- 2 bits per sector for flattened-floor-slope/parallax-sky state;
- 4 bits per sector for simplified dynamic-door role;
- exact reciprocal constants for line spans 2..127, replacing AVR general divide/mod in the line interpolation setup.

A 16-byte open-column bitset accompanies the existing 128-column vertical aperture.  `doom_range_has_gap()` now checks at most 16 bytes instead of scanning individual columns, and `doom_columns_full()` is O(1).

Build portals whose flattened floor and effective ceiling are identical (or whose ceilings are both the same unbounded parallax sky) are geometry-transparent in this textureless renderer.  They are traversed without the four height projections and portal-tightening column loop.  E1L1 contains 223 such wall sides before dynamic door state is considered.

The PC packer also performs conservative compact-space simplification.  It removes only zero-length edges and adjacent collinear edges with the same effective neighbor.  Sector IDs never change.  E1L1 drops from 1,937 source walls to 1,789 renderer walls, while known gameplay/renderer topology remains unchanged.

SPI RAM is not used for ordinary wall records in this pass.  The next useful SPI experiment is a precomputed visibility/order database organized as sequential records by render region and view-angle bucket, so each frame does one seek and then a linear transfer rather than random wall seeks.
