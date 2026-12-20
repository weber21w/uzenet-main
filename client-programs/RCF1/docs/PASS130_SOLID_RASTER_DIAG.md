# Pass 130: constant-color raster isolation

Pass 129 still produced the successful blue SPI-startup marker followed by black.
SPI RAM setup/map upload are therefore upstream of the remaining failure.

Pass 130 keeps the same VSYNC takeover, full register preservation, custom ADPCM4
mixer, manual HSync loop and cleanup, but replaces the active SPI tile renderer
with a constant white 240x224 raster by default.  The diagnostic renderer has the
same hot-path budget as the tile renderer: 17 cycles from the RCALL site to the
first pixel, 240 pixels at six clocks each, and the same nine-cycle line epilogue.
It also deasserts SPI-RAM CS after each line because the mixer still prearms the
VRAM READ transaction.

Expected hardware result:

* brief blue then stable white field: takeover + custom mixer are working; debug
  the SPI/tile renderer next.
* brief blue then black / loss of sync: the problem is still in frame takeover or
  the custom mixer/HSync path, not tile decoding.

The project directory is now permanently named `RCProAm/`.  Future passes should
replace its contents rather than append pass numbers to the root directory.

To temporarily build the normal tile renderer instead:

    make clean && make RCPROAM_RASTER_DIAG=0
