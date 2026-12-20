# Pass 193 - constant-field self-contained loader

Pass 192 still changed `render_lines_count` from 8 to 192 when the preload
finished. Making that change atomic removed an interrupt race, but hardware
still crashed immediately after the first track frame, so the dynamic custom
render-window transition itself remained suspect.

Pass 193 removes that transition entirely.

- The self-contained FAT16/FAT32 SD loader remains unchanged.
- The loading raster stays at the normal 192 visible lines for FAT init, SPI-RAM
  sizing, file traversal, the complete 944128-byte preload, and verification.
- The loading raster performs no SPI accesses, so SD transactions may be
  interrupted by video without bus contention.
- `render_lines_count` is never shortened after startup.
- At the final field edge, the handoff only publishes the prepared gameplay
  frame and clears `m18_loading_raster`.
- SD and SPI-RAM chip selects are explicitly idled and SPI master/F_CPU/2 is
  reasserted once after the preload before the track map is written.
- Scrolling, sprite composition, display lists, map layout, and audio playback
  state are otherwise unchanged; playback remains disabled for this storage
  recovery test.

The intent is to make the post-load video path use the same 192-line field
geometry as the last known-good scrolling/sprite build, while keeping the
bootloader-independent preload.
