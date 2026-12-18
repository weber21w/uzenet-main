# Pass 134 - audio-path isolation

Hardware result from pass133:

- SPI startup passed (brief blue diagnostic);
- the stable pass131 white raster disappeared when the exact MegaBomber pass240 `update_sound` became the kernel mixer;
- one visibly displaced scanline appeared in the lower half and the following VSYNC interval stayed horizontally displaced.

Pass134 therefore stops changing the video shell and isolates the audio side.

## Default build

Plain `make` uses the ordinary Uzebox VSYNC mixer and the unchanged pass131 128-pixel white diagnostic raster. This is the control build. It should establish whether the stock kernel HSync/VSYNC cadence is clean with this custom video mode.

## ADPCM4 alternate build

`make adpcm4` rebuilds with the MegaBomber-derived mixer split from pass133. Its startup now also matches the production scanline-audio initialization more closely:

- `GPIOR0 = 0`
- `GPIOR1 = 0`
- `GPIOR2 = 0` (scheduler phase/epoch)
- split SPI transaction flag cleared
- staged fetch flag cleared
- PA4 forced high before scanline service

The hardware GPIOR registers are not `.bss`; relying on reset/programmer/bootloader state here was incorrect.

No video-shell timing constants were changed in this pass.
