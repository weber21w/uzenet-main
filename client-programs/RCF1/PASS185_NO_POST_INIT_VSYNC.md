# Pass 185 - full init, then true 8-line loader window

Pass184 hardware reached the blue SPI-stage colour and remained there.  In that
build blue was written only after `M18BootFsInit()` returned successfully.  The
next blocking operation was `ClearVsyncFlag(); WaitVsync(1);`, before the short
loading screen was selected.  Therefore the FAT and SPI-RAM initializers had
completed; the post-init VSync wait was the stall.

Pass185 keeps the initialization contract strict:

1. `render_lines_count = 192` and `m18_loading_lines = 192`.
2. Wait one complete long field.
3. Run Bootlib FAT initialization and `SpiRamInitGetSize()` / fallback
   `SpiRamInit()` while the 192-line SPI-free raster is active.
4. After both return, do **not** wait for VSync again.
5. Set `m18_loading_lines = 8` and the kernel render window to 8 lines.
6. Continue immediately with restore/open/seek/copy/verify.

For `VIDEO_MODE=0`, the custom routine consumes all of the lines in the kernel
render window itself.  The two line counts therefore have to match.  Earlier
passes could leave the kernel window at 192 while the custom loading routine
returned after 8 lines, causing repeated custom-mode entries and repeated false
VSync publications inside one field.  Pass185 makes the post-init short screen
a real 8-line kernel window, matching the way short screens are normally used
after storage initialization.

The car demo and its continuous 0..360-degree angle8 rotation are unchanged.
