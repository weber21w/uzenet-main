# Pass 200 - single-camera timing baseline

Hardware result from Pass199: with the black-field guard removed, the two-car
build displays correctly for roughly one second and then repeatedly loses the
runtime, with a brief blue diagnostic/reset-looking field.  Pass197/198 already
showed that reducing four cars to two and replacing the C palette loop with the
MegaBomber-style AVR blitter did not cure the timing failure.

The remaining large scheduling difference from the earlier stable scrolling /
sprite passes is that the normal build still compiled `M18_DISPLAY_LIST=1` and
`M18_SPRITE_VIEW_MASKS=1`.  Calling `M18SetDisplayList(0)` does not compile that
path out: every frame still uses the split-screen run compiler and the raster
still consumes its run table.

Pass200 therefore makes the normal build a true single-camera Mode-18 build:

- `M18_DISPLAY_LIST=0`;
- `M18_SPRITE_VIEW_MASKS=0`;
- two cars remain, preserving the Pass197 controlled workload;
- the Pass198 AVR 4-bpp palette blitter remains;
- the 36-tile RAM pool remains;
- the Pass199 black/loading field guard remains compiled out;
- SD/FAT and ADPCM remain absent from a normal build.

The display-list and view-mask implementation is not removed.  `make split-test`
explicitly rebuilds with both features enabled, so the HUD/split-screen work can
resume once the basic renderer is stable.
