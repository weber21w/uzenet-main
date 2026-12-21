# Tile stamping in assembly

Stamp now runs in `foreground.S`. Its phase-aware C implementation remains
in `tests/reference/stamp.c` for differential checks. Both normal and TAS
builds use the equivalent routine; no gameplay rule or compatibility flag
changes.

The routine retains the column-63 recursive stamp before the left column,
the four-tile decode/descriptor pass, and row-major map, attribute and
panorama writes. Adjacent tiles are copied only when both are selected,
their references match, and attribute bit2 matches. This includes reuse
across the top-right/bottom-left pair. Palette bits and animation phases
keep their original meanings.

Coordinate bytes and intermediate widths remain explicit: descriptor
coordinates and the metadata column truncate to bytes, while y+row can
reach 256. The panorama address keeps the full product `(y+row)*8*134`
before adding its base and doubled column. Mirror widths retain clipping
at column three, and the tile counter retains unsigned-word wrapping.

Fourteen saved registers and no local frame replace eighteen registers
and eight local bytes, saving twelve stack bytes per invocation. The tile
cursor advances instead of being reconstructed; direct SPI writes avoid
small-transfer adapter calls. The SPI transactions, StampRows, ReadTile,
Descriptor, raster, interrupt settings and actor limits are unchanged.
The background encode table is exported for assembly access, without
duplicating or moving its data to SRAM.

## Build and regression results

Normal BL5 flash falls from 61,148 to **60,990 / 61,440 bytes**, recovering
158 bytes and leaving **450 free**. Static SRAM remains **3,881 bytes**,
with a 215-byte stack reserve. The single-file UZE remains 38,704,128 bytes,
with all 114 runtime assets verified against their sources. SHA-256:
`1e26756ee520cd148736374a1e76fd203b3a1d3f07904ee0b372c3144107e9dd`.

`tools/check_stamp.py` passes **139,264 AVR comparisons** with retained C:
all coordinate bytes, all mask bytes, equal/distinct adjacent references,
all sixteen tile-phase patterns, seam recursion, byte truncation, full
panorama addresses, decoded bytes, descriptor calls, metadata payloads,
panorama row payloads, mirror widths and tile-counter wrapping. Ordered
callback traces and the complete 64-byte decoded tile area match.

`tools/check_stamp_emulator.py` passes **784 production rendering comparisons**
through LevelRestorePart, using real SPI data, ReadWorldRow, ReadTile,
Descriptor and StampRows. It covers all sixteen redraw masks at twelve
positions and four phase patterns, including seam and bottom-edge cases,
equal/distinct references and both CHR banks. Backing/visible maps,
attributes, panorama pixels, descriptors, tile counts and return ABI match.
All **768 ISR-free restoration calls** are faster, saving **10..894 cycles**
and averaging **392.94**. Sixteen more calls retain normal interrupts;
interrupt masking occurs only in the timing fixture. Its minimum untouched
stack-guard prefix improves from **128 to 152 bytes**, including recursive
seam calls. This is not a whole-game stack bound. The tested fixture matches
the final production UZE after undoing its drawing-entry jump and CRC.

Three 300-update level-ten runs retain zero missed frames. Health, monster
movement and actor-work samples match the previous build on all updates.
Measured average update cycles improve by about 173 for single-player
walking, 145 for two-player walking, and 162 for two-player walking/shooting.
These measurements include interrupt time. Reports are in `build/stamp/`
and `build/monster-animation/stamp-{one,walk,fire}/`.

The original firmware and sources are in `build/stamp/before/`. Every
emulator run reuses `default/cuzebox.exe`. No full TAS replay or hardware
timing certification was performed for this equivalent conversion.
The uzenet.us publication is unchanged.
