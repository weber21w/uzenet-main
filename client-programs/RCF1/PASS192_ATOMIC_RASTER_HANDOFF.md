# Pass 192 - atomic loading-raster to gameplay-raster handoff

Hardware feedback on Pass 191 was very specific: the loading bar ran for the
expected preload interval, track graphics appeared briefly, and the program then
looked as if it crashed. That strongly places the failure after SD/FAT/SPI-RAM
preload and after initial Mode-18 frame construction.

Pass 191 had one unsafe transition:

1. wait for a fresh VSync while the 8-line loading raster is active;
2. clear `m18_loading_raster`;
3. clear diagnostics / set `rcproam_vm_ready`;
4. only then change the kernel `render_lines_count` from 8 to `FRAME_LINES`.

Video interrupts remain enabled throughout those C stores. If an interrupt fires
between steps 2 and 4, `sub_video_mode_rcproam` sees the gameplay path while the
kernel still owns an 8-line render window. The gameplay renderer is a fixed
192-line timing block, so that mixed state can destroy the surrounding field
schedule immediately after one visible frame.

Pass 192 makes the handoff atomic with `cli()` / SREG restore. While interrupts
are disabled it:

- sets `render_lines_count = FRAME_LINES`;
- clears the diagnostic state;
- marks the Mode-18 frame ready;
- clears `m18_loading_raster` **last**;
- restores SREG only after all fields agree.

The redundant second `M18AudioEnterLoadMode()` immediately before the handoff is
also removed. Audio was already quiesced before the preload, so resetting GPIOR
and mixer bookkeeping there only added another unnecessary state mutation at the
most timing-sensitive point.

No SD/FAT code, SPI-RAM layout, map data, scrolling, sprite compositor, car
orientation tables, or active Mode-18 raster timing is changed.
