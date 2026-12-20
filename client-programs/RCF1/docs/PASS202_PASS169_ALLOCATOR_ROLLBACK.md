# Pass 202 - restore the hardware-working Pass 169 sprite path

Pass 201 showed the same progressive sprite corruption and eventual crash with
only 18 RAM tiles, so reducing the scratch pool did not change the failure.
Pass 169 is the known hardware-working four-car / 36-RAM-tile baseline.

Pass 202 therefore starts from the actual Pass 169 source archive rather than
trying to approximate its behavior in the later generic Mode 18 branch.

Unchanged byte-for-byte from Pass 169:

- `rcproam_spivram_mode.c`
- `rcproam_spivram_mode.h`
- `videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s`
- the 36-tile single-buffer allocator/storage layout
- the fresh-VSync scheduling rule
- the car-specific sparse row-major allocator
- the SPI map-ID run reader and background-tile copier
- the 240x192 single-camera raster and Pass 162/164/165 fixes
- the local stock VSYNC mixer path

The only gameplay-side change is the car source data. The old direct-color test
sprite is replaced by the packed 4-bpp car asset introduced later. The Pass 169
custom compositor still owns allocation and publication; its pixel-copy run now
expands packed palette indices in C. Four palettes are selected in order:
red, green, blue, white.

For this recovery baseline all four cars use source frame zero. Rotation and
flip-table support are intentionally not involved. Once this exact Pass 169
allocation/publication path is hardware-stable with the new palette asset,
rotation can be reintroduced independently.

No SD/FAT, ADPCM, display-list, generic `M18ProcessSprites()`, field guard, or
new palette assembly helper is present in the active path.
