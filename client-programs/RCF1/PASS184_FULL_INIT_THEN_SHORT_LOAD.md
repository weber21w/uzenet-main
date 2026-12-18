# Pass 184 - full raster for Bootlib/SPI-RAM init, short raster afterward

Hardware feedback identified the missing ordering constraint: Bootloader FAT
initialization and SPI-RAM sizing/probing must run while the normal-length video
field is active.  A shortened/idle display can disturb their timing.  Once both
initializers have finished, the display may be shortened for the bulk load.

Pass 184 therefore uses this startup order:

1. Force the kernel render window back to the normal Mode-18 192-line field.
2. Enable the SPI-free loading raster at 192 lines.
3. Discard any stale VSync and wait for one complete 192-line loading field.
4. Run `M18BootFsInit()`.  That performs resident FAT initialization, releases
   SD, runs `SpiRamInitGetSize()` (or the fallback `SpiRamInit()`), and saves the
   FAT state while the screen is still full length.
5. Verify that at least 64 x 64-KiB SPI-RAM banks were detected.
6. Wait for one more complete long field.
7. Only now change `m18_loading_lines` to `M18_LOADING_LINES` (8 by default).
8. Open/seek/copy/verify the appended ADPCM package using the short SPI-free
   loading raster and the existing incremental 128-sector / 16-sector retry
   loader.

The kernel `render_lines_count` remains at `FRAME_LINES` during the short Mode-18
loading raster.  The custom full-frame shell is still entered at the normal
field point; only its internal SPI-free loading loop returns after eight lines.

No gameplay renderer, sprite compositor, scrolling code, car orientation table,
or audio playback code is changed in this pass.  ADPCM playback remains disabled
until the storage loader reaches gameplay reliably.
