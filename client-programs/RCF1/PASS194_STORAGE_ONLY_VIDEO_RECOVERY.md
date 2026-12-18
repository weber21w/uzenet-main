# Pass 194 - video-first recovery with optional storage test

A normal `make` no longer touches SD/FAT. It probes the required 4 MiB SPI RAM,
writes the track map, prepares the four cars, publishes the Mode-18 frame, holds
that static frame for 60 VSyncs, then resumes the same moving-car/scrolling loop.
This puts the primary scrolling/sprite experiment back on the shortest proven
startup path.

The self-contained FAT16/FAT32 loader is retained, but it is now independent of
ADPCM playback and opt-in:

    make storage-test

That build appends `title.ad4`, uses the SPI-free loading raster, copies the file
to SPI RAM, then enters the same non-ADPCM gameplay renderer.

The default and storage-test builds also restore the hardware-proven Pass137 local VSYNC mixer used by the working scrolling/sprite passes. The later no-buffer timing stub is now restricted to the explicit ADPCM build.

The full decoder/runtime is still separate:

    make adpcm4

This separation means an SD or audio regression can no longer prevent basic
Mode-18 scrolling and sprites from being developed and tested.
