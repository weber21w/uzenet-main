# Pass 12 hardware timing test

Pass 12 fixes the one unique first-rendered-line imbalance found on hardware/CUzeBox.

Default build:

```sh
make clean && make
```

Defaults are `ENTRY_TRIM=4 FIRST_DELAY=0 FINAL_DELAY=0`. The expected manual-HSYNC timing is:

- VMODE entry to wasted/alignment CBI: 1356 clocks
- first rendered CBI to next CBI: 1820 clocks
- every ordinary rendered CBI to next CBI: 1820 clocks
- final rendered CBI to terminal CBI: 1820 clocks

`FIRST_DELAY` is now independent and should normally stay zero. If a future hardware test shows a first-line-only discrepancy, tune it explicitly rather than coupling it to `ENTRY_TRIM`:

```sh
make clean && make ENTRY_TRIM=4 FIRST_DELAY=1 FINAL_DELAY=0
```

The HGR/text renderers, SPI-RAM pipeline, and 4-clock pixel cadence are unchanged.
