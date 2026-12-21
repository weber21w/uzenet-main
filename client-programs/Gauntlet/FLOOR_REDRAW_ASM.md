# Floor and object redraw in assembly

LevelFloorFlash and the LevelObject entry now run in `foreground.S`.
Their shared C behavior remains in `tests/reference/floor_flash.c` for
differential checks. Normal and TAS builds share the assembly, without a
new compatibility flag or gameplay exception.

The routine keeps cosmetic and permanent edits distinct:

- Cosmetic modes retain the original wrapped horizontal camera check,
  including the column immediately left of the viewport, and word-sized
  vertical clipping. Clipped calls perform no reads, writes or redraws.
- Mode zero reads the floor art; other modes read the supplied kind. Each
  accepted call copies all palette bits and updates both backing rows.
- Cosmetic updates call FloorVisibleMask before each row's backing writes,
  preserving actors that cover the floor. Only a nonzero accumulated mask
  calls Stamp. The complete byte mask and its second-row shift are retained.
- Mode two bypasses clipping and visibility probes, writes both backing
  rows, then always performs the full LevelRestore. LevelObject enters this
  shared mode directly, including for offscreen replacements.

The cell address retains full byte coordinates and y+row=256. Repeated
address calculations, widened SPI adapters, palette memset and the row
loop are replaced by hardware multiplication, direct SPI transfers, four
palette stores and a shared row writer. Read/probe/write/redraw order and
payloads are unchanged. Eight saved registers replace thirteen in the C
body, with the same nine local bytes; clipped calls need no frame. The old
public clipping wrapper's two extra Y saves are also removed.

FloorVisibleMask, LevelRestore, Stamp, Descriptor, tile expansion, raster,
interrupt handling and actor scheduling remain unchanged. Attribute phase
bits keep their existing animation meaning.

## Build and regression results

Normal BL5 flash falls from 60,952 to **60,884 / 61,440 bytes**, recovering
68 bytes and leaving **556 free**. Static SRAM remains **3,881 bytes**,
with a 215-byte stack reserve. The single-file UZE remains 38,704,128 bytes,
including all 114 runtime assets, verified against their sources. SHA-256:
`03410b4650b8bc8a24fef0d869b610a399cef81266af22bc402a87554967dbb9`.

`tools/check_floor_flash.py` passes **524,288 AVR comparisons** with retained
C. Coverage includes every coordinate byte pair, every X/camera-X pair,
every Y/camera-Y pair, every kind/mode pair, and the LevelObject entry at
every coordinate pair. Ordered art reads, visibility probes, backing writes,
palette bytes and final restore/stamp traces match. Tests retain arbitrary
byte masks, clipping with cached_y+25 above 255, and second-row Y=256.

`tools/check_floor_flash_emulator.py` passes **244 production rendering
comparisons** with actual SPI RAM and the unchanged art, visibility,
restore, stamp, descriptor and tile-expansion helpers. It covers modes
0/1/2, all sixteen overlap masks, tile and palette-only mismatches, CHR
phases, seam clipping, vertical bounds through Y=255 and second-row Y=256.
Backing and visible maps, palettes, panorama pixels, descriptors, tile
counts and return ABI match. All **228 ISR-free calls** are faster, saving
**9..229 cycles**, averaging **210.54**. Sixteen additional calls retain
normal interrupts; masking is confined to the timing fixture. Its minimum
untouched stack guard rises from **124 to 133 bytes**, which is not a
whole-game stack bound. The tested fixture matches the production UZE
after undoing its drawing-entry redirect and firmware CRC.

A 300-update level-ten two-player walking/shooting run retains zero missed
frames. Every health, monster-movement and actor-work sample matches the
previous build. Average measured time is 85,415.21 cycles, maximum 110,846.
This path rarely uses floor redraw; its average improvement is only about
3.37 cycles per update. Reports are in `build/floor-flash/` and
`build/monster-animation/floor-flash-fire/`.

The original firmware and sources are in `build/floor-flash/before/`.
Every emulator run reuses `default/cuzebox.exe`. No full TAS replay or
hardware timing certification was performed for this equivalent conversion.
The uzenet.us publication is unchanged.
