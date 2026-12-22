# SNES-inspired visual detail: local build 55

The title retains the current 96x32 7800 letter silhouettes while transferring
sampled texture per letter from the full SNES word. Narrow dark fissures are
retained where the native resolution resolves them; this is an adaptation,
not a pixel-exact SNES copy. The approved source is an indexed PNG at
assets_png/joust_title_textured.png. Normal builds consume that PNG without
requiring the SNES ROM, emulator core, capture states, or reference screenshots.
The offline transfer_snes_title_texture.py tool needs the captured reference.

Title data is now full extended-palette pairs, PackBits compressed to 1,232 bytes
versus the previous two-bit 595 bytes. DrawTitleArt expands directly into the
same 45 logo tiles plus three border tiles. A private title palette preserves
white text and the independently animated border slot. A main-loop local flag
restores the full game palette when leaving the title. Gameplay palette and
background geometry/pixels are unchanged. Kernel sources are unchanged.

assets/snes_font_adapted.json contains all ten digits and 26 capitals extracted
from the captured SNES 2bpp VRAM first bitplane (digits even tiles 0..0x12,
capitals even tiles 0x16..0x48). M/W are narrowed from seven to five pixels.
Zero uses O's outline because 7800 messages encode O as zero. Existing lowercase,
punctuation, all-white text inks, five-column storage and eight-pixel cell
spacing remain. The source JSON must accompany future source releases, along
with the textured PNG. The normal asset generator includes the new font.

Approved warm bird shading is factored into tools/joust_sprite_details.py and
applied in the shipping asset generator. P1/P2 leg inks match; P2's pale neck
remains distinct. All changed body/rider opacity masks match the original,
including flipped coverage. Gameplay keeps its existing 15-color palette and
sprite geometry. Other enemy body families retain their original colors.

Background format is not restricted to 2bpp: Mode 13 extended pairs can represent
all ordered pairs of the 15 shared colors. The imported 7800 background objects
start from two-bit source data. Extra static tile detail is possible without
extra sprite RAM tiles, but unique tile count, flash placement and palette
sharing need budgeting. The rejected warm-background preview was not adopted.

Validation: local ROM 55, 60,596 program bytes, 844 application bytes free,
2,288 fixed SRAM bytes, 49 RAM tiles, 240 stack bytes. Thirteen gameplay scenes
and a dedicated 300-field title run pass at 60 Hz video / 30 Hz composition,
with zero sync, pixel, cadence or compositor-overrun errors. Minimum untouched
stack guard is 54 bytes. Font renderer tests pass; menu runtime checks cover
four skill labels, sixteen dismissals across both pads, and 32 title/game
palette transitions. The title video test independently compares logo pixels
against the indexed source PNG. No fresh paired-network test was needed for
these visual changes; prior gameplay/network logic is unchanged.

All 47 kernel source hashes match iteration 165. The 123,804-byte appended
sample pack is unchanged at UZE offset 61,952, with spiram=2 and sd=fast hints.
ROM SHA256: 87a18542f7e059a32a62b9bb910e9475b27b8dd6a5a3ddf346452a013398cc59.
Source provenance: 4bca81885ddfdda7e91566040f649dacb48be976df243efdb0cb610ece063a46.
Report: default/native/iteration184-verification.json.
Archive: default/native/iteration184-build55/.
Actual emulator title image:
default/native/snes-detail-previews/build55-title.png.

Local only. Public UzeNet remains build 50.
