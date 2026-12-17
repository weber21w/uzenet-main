# Pass 13: full-screen hunting sprite stress test

This pass tests the part of Oregon Trail that is most likely to stress the
custom 280x192 renderer: several moving white hunting sprites over a static HGR
background.

## Architecture under test

The scanline renderer is unchanged from pass 12. It still reads only 40 HGR
bytes per visible line from the writable framebuffer in SPI RAM.

The game side now keeps two 7682-byte pages:

- bank 0 `$0000`: writable/display HGR page
- bank 0 `$2000`: pristine static background copy

For every game frame:

1. restore every old sprite rectangle from the pristine SPI-RAM background;
2. move all sprites by pixel-granular X/Y velocities;
3. read/OR/write every new sprite rectangle into the writable display page.

All old sprites are erased before any new sprite is drawn, and new sprites are
read/OR/write composited, so sprite/sprite overlap is safe.

The stress animal is a 28x19 white silhouette extracted from the supplied
hunting capture. Seven pre-shifted versions are generated so X can move by one
pixel without runtime shift loops. At worst an animal touches five HGR bytes per
row.

## Default stress load

`make clean && make`

builds:

- `SCENE=HUNT`
- `SPRITE_TEST=1`
- `SPRITE_COUNT=6`
- full 280x192 HGR
- six independently bouncing 28x19 sprites, updated every 60 Hz frame

Worst-case static SPI accounting for six sprites:

- 456 row transactions/frame
- 2280 framebuffer payload bytes/frame
- 4104 SPI wire bytes including command/address bytes
- 2.293 ms raw serial-transfer floor at F_CPU/2 SPI; AVR/C overhead is extra

This is deliberately a real implementation stress test, not merely a bandwidth
estimate.

## Overrun detector

The renderer toggles `SYNC_FLAG_FIELD` at the end of each active field. The
sprite updater snapshots that bit before starting and compares it after all
SPI work. If the *next* active field had to interrupt the updater, the bit has
changed by the time C resumes.

On any such overrun:

- the Uzebox LED latches ON;
- CUzeBox `debug_port2` increments;
- `debug_port1` contains the configured sprite count.

A clean stress run should show smooth 60 Hz motion, no framebuffer corruption,
and an overrun count of zero.

## Useful builds

```
make clean && make SPRITE_COUNT=4
make clean && make SPRITE_COUNT=6
make clean && make SPRITE_COUNT=8
make clean && make SPRITE_COUNT=10
```

Six is the intended realistic stress point. Eight is aggressive. Ten is meant
to find the failure boundary, not as a game requirement.

To return to the mixed status test:

```
make clean && make SPRITE_TEST=0 SCENE=STATUS MIXED=1
```

## What this proves / does not prove

If six moving sprites run with zero overruns, it proves that a practical
hunting-style dirty-rectangle compositor can coexist with the full 280x192
SPI-RAM renderer at 60 Hz. It does not commit the final game to this exact
sprite format; once the original hunting sprite format is fully decoded we can
replace the temporary mask source without changing the framebuffer strategy.
