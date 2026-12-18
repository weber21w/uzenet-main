# Pass 138 - 240-pixel / six-clock control raster

Pass 137 is the first hardware-proven baseline in this series: a stable solid
white frame with good HSync using the conventional Mode23 shell and the bundled
stock VSYNC mixer.

Pass 138 changes exactly one timing component in the default control build: the
active row is now 240 constant-white pixels at six AVR clocks per pixel. SPI VRAM
and the RC Pro-Am tile renderer remain disconnected.

The first-pixel phase is deliberately identical to pass 137. The Mode23 row takes
1434 clocks from the RCALL instruction through return. The new 240x6 row takes
1466 clocks, exactly 32 clocks more. Therefore the shell's post-render wait is
reduced from 68 to 36 clocks. Total HSync-to-HSync cadence is unchanged.

Build the new default test with:

    make clean && make

The previous hardware-proven pass137 raster remains available without changing
source:

    make control128

Expected pass138 hardware result: the same stable white active area / good HSync,
but generated as 240 pixels at the final renderer's six-clock pixel cadence.
