# Hardware test — pass 9 boundary HSYNC calibration

Pass 8 proved that the ordinary 280x192 scanline cadence is essentially correct, but the CUzeBox timing markers showed two small opposite-sign boundary errors:

- the initial alignment/wasted-line manual HSYNC was slightly late;
- the terminal manual HSYNC after the last rendered line was slightly early.

Pass 9 does **not** alter the pixel renderer, SPI pipeline, scene position, or the 1820-clock cadence of ordinary rendered scanlines.

## Default correction

```text
ENTRY_TRIM=8
FINAL_DELAY=8
```

`ENTRY_TRIM` advances only the initial boundary CBI. The same number of clocks is immediately added to the first line's post-HSYNC wait, so the first visible pixels and all following ordinary HSYNC pulses stay at their pass-8 absolute timing.

`FINAL_DELAY` delays only the terminal manual CBI after the 192nd rendered line.

## Build

```sh
cd demos/OregonTrail/default
make clean && make
```

The build should print:

```text
HSYNC edge calibration: ENTRY_TRIM=8 FINAL_DELAY=8 clocks
```

## Fine tuning

Both values can be changed without editing source:

```sh
make clean && make ENTRY_TRIM=6 FINAL_DELAY=10
```

Use changes of 2 CPU clocks while calibrating. Increasing `ENTRY_TRIM` moves the initial/wasted-line marker earlier. Increasing `FINAL_DELAY` moves the terminal marker later.

The default pass-9 values were chosen from the pass-8 CUzeBox capture; they are still hardware/emulator calibration values rather than assumptions baked into the normal scanline timing.
