# Pass 09 - Mode 18 HSync/startup recovery

The first split-HUD hardware/emulator test displayed recognizable background
pixels, but the raster flickered, HSync was visibly unstable and the frame could
collapse after startup.

The main timing error was in the Jump'n'Bump Makefile rather than in the copied
Mode-18 assembly: the project inherited `-Wl,--relax` from its old Mode-3 build.
Mode 18 deliberately uses **absolute `CALL` instructions** for `hsync_pulse` and
the hot scanline renderer, and its waits explicitly pay for the absolute CALL
cycle cost. AVR linker relaxation is therefore unsafe: it is allowed to replace
an in-range CALL with a shorter RCALL and invalidate the hand-counted line.

Pass 09 therefore:

- removes linker relaxation from the Mode-18 link (legacy Mode 3 may still use it),
- makes the hardware-proven 240-pixel SPI/flash timing options explicit,
- adds a post-link `avr-objdump` check that rejects a relaxed RCALL to either
  cycle-sensitive raster target,
- adds `spiram=2` to `gameinfo.properties` so `.uze` emulators/frontends know the
  game requires SPI RAM,
- keeps `rcproam_vm_ready=0` until the first complete game/camera/sprite frame is
  prepared, matching the proven Mode-18 startup ordering.

No playfield, HUD, collision, camera, or rabbit graphics representation changed
in this recovery pass. The 240x176 arena + 240x16 fixed HUD split is retained.
The 16-bit row-dictionary renderer remains deferred until this 8-bit baseline is
stable.
