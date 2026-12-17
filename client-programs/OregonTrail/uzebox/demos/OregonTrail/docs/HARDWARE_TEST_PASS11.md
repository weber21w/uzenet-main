# Hardware test — pass 11 edge refinement

Pass 10's mixed HGR/text capture confirms that the ordinary scanline cadence is
stable. The remaining visible timing error is limited to the manually generated
frame boundaries.

The previous 8-clock calibration was too large. Pass 11 halves both corrections:

```text
ENTRY_TRIM=4
FINAL_DELAY=4
```

This does not change any ordinary rendered line. The HGR and text renderers both
remain 1510 clocks and normal HSYNC-to-HSYNC cadence remains 1820 clocks.

`ENTRY_TRIM` advances the alignment/wasted-line pulse. Its matching first-line
recovery keeps the established middle-of-frame phase unchanged. Reducing it from
8 to 4 clocks halves the visible entry/first-line phase discontinuity.

`FINAL_DELAY` affects only the terminal pulse after the final visible line.
Reducing it from 8 to 4 clocks moves that pulse earlier by one output-pixel
period.

Build normally:

```sh
cd demos/OregonTrail/default
make clean && make
```

For sub-pixel-period tuning use two-clock steps, for example:

```sh
make clean && make ENTRY_TRIM=2 FINAL_DELAY=4
make clean && make ENTRY_TRIM=4 FINAL_DELAY=2
```
