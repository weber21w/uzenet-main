Source WADs for optional map regeneration belong in this directory.

The default MegaDoom bundle builds from the supplied headers and support blobs;
it does not require an IWAD. See ../WADS.md for the bundled map sources.

To regenerate the Jaguar Doom headers, supply iwads/doom_jaguar.wad and run
make jaguar-doom1-maps from default/. JAGUAR_WAD overrides that input path.
The generator reads Jaguar big-endian directory fields and compressed lumps.

The explicit E3M8 single-engine target requires a PC Doom IWAD supplied as
iwads/DOOM.WAD, or a path supplied through E3M8_WAD.
