# Dedicated graphics SPI bursts

`platform/graphics_bus.s` gives nonzero 8-bit graphics transfers their own
assembly implementation. Command/address bytes use 17 clocks; reads retain
their read-before-write ordering and 18-clock data cadence. Write data uses
17 clocks per byte. The last transfer completes before chip deselection.
The existing raster exclusion guard, audio refill cadence and generic 16-bit
kernel transfers used by music and sound remain unchanged.

The linked model compares every length 1..255 in both SPI banks against the
previous ROM. It checks complete command/data streams, all SRAM and SPI
contents, preserved registers, chip selection, busy ownership and transfer
completion. Another 780 interrupt cases exercise the real guard with synthetic
HSync and scanout delays. Native emulator checks separately cover the actual
kernel, gameplay, both audio lanes, menus, rollback and scanout timing.

The profiler now includes the dedicated graphics entry/byte markers in SPI
totals. Old ROMs retain their generic counters without double counting.

The machine-readable measurements and exact-ROM validation are frozen in
`build/asm-graphics-summary.json` and `build/asm-graphics-evidence`. Whole-render
times include scanout and raster waits; cached swaps are counted separately.
Consistent rendering within 20 ms remains unfinished. Physical hardware and
SD-card timing bounds remain unverified.

The final `BARBARIN.UZE` traces contain 48 evaluations per workload, with
composition means excluding cached swaps. The preceding ROM is the validated
presentation-helper build. Renaming also changes the boot phase of SD lookup;
these figures include actual interrupt/raster waits, not just burst CPU costs.

| Workload | Previous mean | Current mean | Previous maximum | Current maximum | Calls over 20 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Moving | 18.753 ms | 18.563 ms | 26.818 ms | 26.615 ms | 1 to 1 / 26 |
| Wound | 16.091 ms | 15.573 ms | 28.115 ms | 27.365 ms | 4 to 3 / 48 |
| Camera offsets | 18.795 ms | 18.478 ms | 26.809 ms | 27.510 ms | 1 to 1 / 26 |
| Pose changes | 22.818 ms | 22.417 ms | 30.316 ms | 29.067 ms | 28 to 21 / 48 |

Late compositions fall from 34 to 26 of 148. The camera maximum increases;
not every call improves. The music-plus-two-effects stress trace has a maximum
9.082 ms service gap and no underruns. These are finite emulator workloads.

Flash uses 61,372 / 61,440 bytes; static SRAM is 3,601 / 4,096. SPI reservations
remain 130,928 / 131,072 bytes. Packed assets and canonical gameplay are unchanged.
