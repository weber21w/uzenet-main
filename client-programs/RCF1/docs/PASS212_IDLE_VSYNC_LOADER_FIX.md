# Pass 212 - diagnostic-idle VSync recovery

Pass211 hardware remained on diagnostic color `0x1c` before any SD/FAT work.
The cause was a regression introduced by the Pass169 rollback: the
`rcproam_vm_ready == 0` idle video branch painted the diagnostic color and
returned without publishing `SYNC_FLAG_VSYNC`. `M18AudioLoadBegin()` then
called `WaitVsync(1)` and could wait forever.

Pass212 restores the already-established Pass178 contract. The idle branch
still performs no SPI-RAM map access and does not enable the gameplay raster,
but once per custom-mode field it now publishes the same VSYNC flag transition
as the normal renderer. This makes `WaitVsync()` / `WaitFreshVsync()` usable
during the incremental audio preload.

No changes are made to the Pass205 direct 8-bpp sprite renderer, the Pass169
36-tile compositor, camera scrolling, diskio/micro-FAT parsing, buffered ADPCM
decoder, or audio package.
