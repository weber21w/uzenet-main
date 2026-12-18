# Pass 187 - restore MegaBomber's explicit FadeIn contract

Pass186 copied the current MegaBomber Mode-1 kernel but did not copy one critical
piece of `intro_main.c`: MegaBomber's kernel deliberately initializes `DDRC=0`,
leaving the video DAC tri-stated/black until the application has populated VRAM.
The real MegaBomber intro then explicitly calls `FadeIn()` before its first
visible field.

Pass186 drew its diagnostic tiles and entered BootFs without ever calling
`FadeIn()`.  Therefore the parent could be running normally while the television
remained black.  The same omission also made the fatal diagnostic invisible.

Pass187 adds the missing application-side contract:

    Fill(TILE_INIT);
    FadeIn(1,false);
    WaitVsync(1);
    BootFsInit();

`Fatal()` also calls `FadeIn(0,false)` before waiting forever, so FAT/SPI-RAM
errors are now visible even when they happen very early.

No BootFS, SPI-RAM, dependency, Mode-18, car-orientation, or raster timing code
is changed in this pass.
