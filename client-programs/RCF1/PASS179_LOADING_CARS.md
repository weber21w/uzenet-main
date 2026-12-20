# Pass 179: full-field FAT warmup + short bulk loader + supplied cars

Observed pass-178 state: stable HSync, permanently green diagnostic output.
Because green is set immediately before FAT initialization, the failure is before
the 4 MiB probe, file search or bulk copy.

Pass 179 changes the FAT phase from the `ready==0` immediate-return field to a
full 192-line solid Mode-18 raster with no SPI accesses, waits 36 fields before
calling Bootloader FAT init, and only then drops to an 8-line raster for the
expensive copy. Sound and ADPCM SPI ownership remain disabled throughout load.

The old `assets/test_sprite.*` car has been removed from the active source tree.
The supplied 16x272 PNG is now the sole car art source. Seventeen source frames
plus optional generic Mode-18 X/Y source flips reproduce the supplied 64-angle
metasprite table exactly.
