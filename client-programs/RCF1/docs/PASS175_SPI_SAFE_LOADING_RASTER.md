# Pass 175 - SPI-safe loading raster

The ADPCM loader previously entered while `rcproam_vm_ready==0`, so the custom mode
returned immediately throughout FAT initialization. The long copy was also visually
indistinguishable from an error.

The new startup contract is:

1. `M18AudioEnterLoadMode()` disables audio stream state, mixer SPI ownership and
   centers the DAC.
2. Enable the compile-time optional `M18_LOADING_RASTER`. It draws only
   `M18_LOADING_LINES` (8 in this diagnostic) of a solid color and performs no SPI
   map reads. FAT/SD initialization therefore gets normal field service without bus
   contention.
3. After FAT succeeds, wait until `sync_pulse` is outside the display window and set rendering to zero lines.
   Capacity probing, UZE seek, the 944128-byte SD->SPI copy, and verification run
   with no video-side SPI access.
4. On success, keep rendering off while the game writes the track map and prepares
   the first compositor frame. Then restore the 192-line raster only when the kernel `sync_pulse` is outside the display window.
5. On loader failure, restore the 8-line raster before returning, so the diagnostic
   color remains visible instead of hanging on a featureless black screen.

A zero-line bulk copy is faster than a partial raster. The 8-line mode exists only
for the SD initialization/diagnostic phase.
