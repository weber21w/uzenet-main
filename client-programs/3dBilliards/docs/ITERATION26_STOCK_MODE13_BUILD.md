# Iteration 26 — stock Mode 13 build integration

The game now uses the normal Uzebox kernel build path for Mode 13.

## Root cause of the link failure

The previous Makefile compiled the assembly video core but omitted
`uzeboxVideoEngine.o`. That object compiles `uzeboxVideoEngine.c`, which
includes the selected mode's C source through `VMODE_C_SOURCE`.
For Mode 13, it therefore provides `free_tile_index`, `RestoreBackground`,
`VideoModeVsync`, `InitializeVideoMode`, `DisplayLogo`, `SetPalette`, and the
standard video-engine integration used by `WaitVsync`.

## Build changes

The kernel object list now matches stock Uzebox demos:

- `uzeboxVideoEngineCore.o`
- `uzeboxCore.o`
- `uzeboxSoundEngine.o`
- `uzeboxSoundEngineCore.o`
- `uzeboxVideoEngine.o`

The project no longer uses renamed `vm13*` objects or a local video-mode
source tree.

The repaired non-scrolling Mode 13 renderer uses the complete tile-table
pointer, so the obsolete forced `PoolTableTiles` placement at flash address
`0x0100` has also been removed.

## Build

```sh
cd uzebox/demos/Uze8Ball/default
make clean && make safe
```
