# Original score plaque: published build 59

The supplied 7800 ROM draws scores on a flat dark-olive plaque enclosed by
its base platform, with gold bottom edges, a centre divider and shaped endcaps.
Black remains outside the platform. A fresh ProSystem capture confirms this;
836 background pixels checked against the original display-object decoder have
zero mismatches. The new native capture matches all 896 plaque/endcap pixels,
including the previously restored dual-score ink. Existing white-only life-icon
masks are retained: the original icons' small black interior details are still
omitted. This is a score-background correction, not a claim of complete graphical
parity with the original game.

Only the eight score scanlines (y168..175) return to the unmodified 7800 scenery.
Other SNES-derived scenery detail remains. Two original endcaps replace the
pruned background cells. Three compact background tiles provide the shared
flat plaque and its two centre-divider cells. Unused legacy 5x7 life-icon tiles
are removed; the custom HUD uses the original 3x5 outlines instead.

A standalone AVR raster emits the combined 96-pixel-wide dual-score field directly without
allocating RAM tiles. A five-row, 80-byte font table feeds a 58-byte bitmap in
the compositor's existing admission scratch. Two final zero icon-row bytes reuse
guaranteed-empty bytes in the same scratch. The bitmap is rebuilt after
admission and composition; an early blanking guard and one additional reserved
scanline keep scratch writes away from scanout. The original twelve retained
VRAM bytes still hold the normalized character IDs across logic fields.

Two shift registers select the centre-divider tiles without changing the
nine-cycle pixel spacing. Active video starts at cycle 328, spans 1,440 cycles,
and keeps 1,820 cycles per line and 476,840 per field. The font occupies a
previously unused background alignment gap; title border lookup bytes move to
ordinary flash. Shared kernel sources and firmware are untouched.

Program: 61,436 bytes, four application bytes free. Fixed SRAM: 2,288 bytes;
49 RAM tiles and a 240-byte stack reserve. The ROM still appends the unchanged
123,804-byte SFX pack at offset 61,952; total UZE size is 185,756 bytes.
SPI RAM and SD metadata remain 2 and 3.

All 14 standard video scenes pass (5,720 fields), along with focused score
checks using both audio backends and synthesized priority stress. DAC pixels,
source sprites, nine-cycle holds, sync, composition deadlines, image retention
and cadence have zero failures. Minimum untouched video stack guard: 54 bytes.
Paired networking passes 105 matched states, late join at step 40 with a
61-field transfer, 145 steps per peer, solo restart, both-seat re-entry and
prediction isolation. Both audio backends pass; UART errors are zero, maximum
line deviation is two cycles, and the paired stack guard retains 48 bytes.
Hardware testing is not claimed.

Cleanup: lossless NTFS compression reclaimed 8,000,574 bytes (about 7.6 MiB)
in generated outputs. Automatic approval review blocked deletion, including a
retry naming four generated captures; no reason beyond policy rejection was
provided. No files were deleted. Original assets and release files are preserved.

Report: default/native/iteration188-verification.json.
Archive: default/native/iteration188-build59/.
Published on UzeNet as v1 development, compatibility build 59. Public ROM
and release hashes are verified; previous release history is retained.
Release: https://uzenet.us/downloads/joust-v1-development-build59/
