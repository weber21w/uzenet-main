# Pass 195: foreground overrun guard + correct car DAC colors

Hardware on Pass 194 displayed the already-prepared track/sprite frame for
almost exactly the intentional one-second hold, then failed as soon as runtime
frame preparation began.  That distinguishes the stable active raster from the
foreground rebuild path.

The important asymmetry is that the first `M18ProcessSprites()` runs before the
SPI renderer is active, while every later call can overlap the next field if it
runs beyond vertical blank.  The compositor performs SPI-RAM map-ID reads and
rewrites the one RAM-tile/hot-row scratch set.  Letting the active raster begin
in the middle of either operation can corrupt the SPI transaction or make the
raster consume a half-built descriptor.

Pass 195 therefore compiles the full-field SPI-free loading raster into the
normal video build and raises `m18_loading_raster` around the complete runtime
`M18PrepareCamera()` + `M18ProcessSprites()` window.  If preparation finishes in
blanking, the flag is cleared before the next active field and nothing changes
visually.  If it overruns, the next field is deliberately rendered without SPI
and gameplay resumes from the newly completed frame instead of racing it.

The blue-tinted cars were a separate asset bug. `build_car_assets.py` encoded
RRRGGGBB while the track converter and Uzebox DAC use BBGGGRRR.  The converter
is corrected and all 17 source frames are regenerated from `car_sprites.png`.
