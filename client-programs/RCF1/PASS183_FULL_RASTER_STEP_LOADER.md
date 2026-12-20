# Pass 183 — full-raster MegaBomber-style loader step ownership

Pass 182 still stopped on the SPI-stage diagnostic. Two loader details were not
actually equivalent to current MegaBomber.

1. Mode 18 is `VIDEO_MODE=0`. The stock Uzebox kernel only gives Mode 1 a
   dynamically shortened render window. Pass 182 returned from the custom mode
   after 24 scanlines while the kernel still considered the full 192-line custom
   render window active. That can cause repeated custom-mode entries within one
   field and makes VSync ownership unreliable.
2. Pass 182 inserted `WaitVsync()` after SPI probing, before file open, and after
   every transfer burst. Current MegaBomber's `BootFsIntroLoadStep()` does not
   wait for VSync internally. It performs a bounded transfer step and returns.

Pass 183 therefore keeps the SPI-free loading raster at the full 192 lines for
all FAT, SPI probe, file traversal, copy, retry and verification work. The audio
loader is split into `M18AudioLoadBegin()` and `M18AudioLoadStep()`; Step copies
up to 128 sectors at F_CPU/2 or 16 sectors on the conservative retry and never
calls WaitVsync.

Solid stage markers are set immediately before FAT init, SPI capacity check,
FAT-state restore, root-file search, dependency seek, copy and verification.
Thus a future stall identifies the actual blocking operation instead of merely
showing the last frame yielded before it.

The 135/68-cycle timing-only mixer remains unchanged and ADPCM playback remains
quiescent. The new 17-frame car art and continuous angle8 0..255 rotation are
unchanged.
