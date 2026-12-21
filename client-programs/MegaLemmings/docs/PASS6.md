# Pass 6 - hybrid tile HUD and full external Lix pack

## Video

The old bitmap HUD is gone. Sixteen physical scanlines of 224-pixel direct-color
8x8 ROM tiles are now rendered before the unchanged 128-scanline 80x64 bitmap.
`FRAME_LINES` is therefore 144 and `FIRST_RENDER_LINE` moves from 68 to 60 to
keep the larger active region vertically centered.

The top renderer uses a six-clock direct-color pixel cadence and a double-
buffered 28x2 tilemap. The bottom renderer retains the proven Bumble framebuffer
SPI/SRAM presentation paths.

## Level 2 landing regression

MegaLemmings used `UL_SAFE_FALL=28`, which was too low for geometry converted from Lix
at 1/2 scale. Pass 6 changes the thresholds to 63 safe-fall pixels and 30 pixels
before a Floater opens, matching 126/60 source-pixel Lix distances at half scale.

## Level database

The converter now traverses `levels/tutorial` and `levels/single` and writes all
874 source levels into `default/MEGALEMM.DAT` (~6.99 MB). Level IDs and game APIs
are `u16`; no 255-level ceiling remains.

The pack is appended to MegaLemmings.uze as a build dependency and read through Petit
FatFs from absolute dependency base 61,952. The old three-level `levels_data.c`
has been removed from the build.

## Compatibility flags

Every source level is imported. Directory flags identify levels whose source
uses mechanics not yet represented by the classic MegaLemmings engine. The current
pack has 71 entries with no unsupported-mechanic flags. The selector displays
READY/SCALED/ADAPTED rather than hiding the other imported levels.

## RLE correction

While validating all 2,622 streams, the new bulk pack exposed a PackBits encoder
boundary bug: a two-byte literal beginning at literal position 127 could produce
a 129-byte literal, whose control byte 128 decodes as a repeat. The encoder now
caps the packet before adding that run. Full-pack decompression validation is a
build prerequisite.
