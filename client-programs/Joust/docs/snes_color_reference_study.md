# SNES color reference study

Analysis only; production Joust remains verified local build 54, public build 50.
No shipping assets, palette, runtime, kernel or firmware were changed.

The user-supplied 512 KB Williams Arcade's Greatest Hits SNES ROM was booted
in a separate SNES9x libretro core. Captured Joust frames are 256x224. The title
capture has 82 visible RGB colors; its banner crop has 81. Gameplay samples
have 11, 13 and 16 visible colors. All 16 in the last sample remain distinct
when independently rounded to the full RGB332 DAC gamut. They collapse to 10
when independently mapped to our existing fixed palette. These sampled frames
do not bound all waves, actors or effects. RGB565 emulator captures and theoretical
nearest RGB distances are used; physical display color was not measured.

The strongest visual opportunity is the shaded title. A separate title palette
can reserve black, UI yellow/white and the animated border slot while assigning
11 further inks to the logo. The preview uses 14 image colors and leaves slot 6
unused for border cycling. A direct 96x32 resize trial has 46 distinct nonempty
8x8 tiles; with three border tiles it fits exactly 49 RAM tiles. Compressed
extended-palette pair bytes total 1,070 versus 595 for the current 2bpp title,
475 bytes more. The existing build has 1,522 application flash bytes available.
Decoder changes, mapping, palette storage/restoration, linker alignment and actual
runtime timing still need a real build. The raw trial is not a chosen replacement:
letter readability and the different artwork proportions need visual judgment.
PackBits and extended-pair encoding were independently round-trip checked.

For gameplay, retain the 7800-native silhouettes, dimensions, anchors and
transparency masks and transfer selected SNES highlights/shadows at that grid.
Current actor sources already use packed 4bpp, so extra opaque pixel colors do
not inherently need a larger sprite format or extra destination cells. They can
reduce source tile/row deduplication, increasing flash; the result needs a build
and compositor comparison. The fixed 15-color gameplay palette is already full;
recoloring toward all SNES browns/blues would trade away existing fidelity.
Selective detail should be tried before wholesale palette replacement.

Artifacts are under default/native/snes-reference/ (excluded from the normal
source release archive): color-comparison.png, title-96x32-trial.png,
color-study.json, captures, VRAM/RAM dumps and save states. The input ROM and core
are not bundled into the tools. capture_snes_reference.py accepts an explicit core
and ROM and scripted frame/button events; analyze_snes_reference.py repeats the
color and data-size measurements from the captures. Source/core/ROM hashes are
recorded in the JSON report. No new UZE was built or published.
