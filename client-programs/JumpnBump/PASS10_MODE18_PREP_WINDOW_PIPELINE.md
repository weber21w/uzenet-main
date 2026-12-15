# Pass 10 - Mode 18 preparation-window pipeline

The pass-09 capture showed that the six-clock background raster is now largely
correct: the arena and rabbits are visible, but the field still flickers and the
bottom/HUD region is badly corrupted.  That symptom is consistent with the
single-buffer Mode-18 frame builder starting too late in the non-active portion
of the field.

Pass 09 waited for a fresh VSync and then did all controller polling, Jump'n'Bump
physics/collisions, camera work, HUD SPI writes and the full 36-RAM-tile sprite
rebuild.  The R.C. Pro-Am stress demo has only trivial car motion before its
compositor; Jump'n'Bump's physics is much heavier.

Pass 10 splits rendering into two stages:

1. `jnb_prepare_render_state_m18()` computes camera coordinates and four rabbit
   descriptors only.  It touches ordinary SRAM and can run before the sync
   boundary.
2. `WaitFreshVsync()` discards any stale field boundary and waits for a genuinely
   new one.
3. `jnb_commit_render_state_m18()` performs the HUD SPI writes, camera SPI cache
   refresh and `M18ProcessSprites()` immediately at the start of the new
   preparation interval.

No game physics or controller polling now consumes the compositor's post-field
headroom.  If game logic itself ever spans a field, the fresh-VSync helper waits
for the following boundary before touching Mode-18's live scratch state.

A `make mode18-static` diagnostic target is also included.  It prepares one
complete frame before enabling the raster and never rebuilds it.  If the normal
build still flickers but this target is stable, the remaining problem is frame
preparation cost/headroom rather than the scanline renderer itself.
