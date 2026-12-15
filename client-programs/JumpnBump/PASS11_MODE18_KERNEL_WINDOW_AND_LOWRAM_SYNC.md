# Pass 11 - kernel render window + low-RAM sync recovery

Pass 10 changed the preparation order but hardware looked unchanged.  The next
comparison against the known Mode-18 reference found that Jump n Bump never
published the kernel rendering envelope with
`SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES)`.  The private raster
still emits 192 scanlines, but the surrounding stock kernel must be told to use
the same field window.  Pass 11 now does this immediately after `ready=1`,
matching the reference game.

The default Mode-18 target also replaces `soundMixerVsyncControl.s` with the
timing-only `soundMixerM18Sync.s`.  It reproduces the proven 135-cycle HSync /
68-cycle EQ contract, writes unsigned silence (128) to the DAC, and allocates no
524-byte `mix_buf`.  Jump n Bump carries considerably more gameplay SRAM than
the original four-car diagnostic, so recovering those bytes gives the stack a
meaningful safety margin while video is being stabilized.

`make mode18-buffered-sync` retains the old buffered silent path as an A/B
diagnostic.  The one fixed HUD boundary needs one split slot, so
`M18_MAX_SPLITS` is reduced from 2 to 1.
