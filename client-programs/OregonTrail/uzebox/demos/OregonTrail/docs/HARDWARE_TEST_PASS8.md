# Hardware test pass 8: HSYNC period correction

The first successful CUzeBox image proved that the 280x192 SPI-RAM renderer and HGR codelets are working, but exposed a horizontal timing drift: normal rendered-line HSYNC arrived early at the right edge, while the initial alignment pulse appeared late relative to that shortened cadence.

The two observations have one cause. The previous source-level check targeted a 1495-cycle render function by copying Mode 9's old renderer comment. For this custom kernel/audio path, direct cycle accounting requires a **1510-cycle renderer** so the complete manual HSYNC-to-HSYNC period is exactly **1820 clocks**, matching `HDRIVE_CL + 1`.

The renderer's shutdown sequence is also 8 clocks, not 7. Therefore the correction is:

- old tail pad: 176 clocks
- new tail pad: 190 clocks
- net line correction: +14 clocks
- pixel cadence and left edge: unchanged

The initial alignment itself is left unchanged because it is already exact:

```text
VMODE_FUNC entry TCNT1 = $0234
HSYNC CBI target       = $0068
line period            = 1820
required delay         = 1820 - $234 + $68 = 1360 clocks
implemented            = WAIT 1314 + setup 43 + RCALL 3 = 1360 clocks
```

The preflight now asserts all three timing invariants:

```text
renderer total:                    1510 clocks
manual HSYNC-to-HSYNC period:      1820 clocks
initial VMODE_FUNC-to-HSYNC delay: 1360 clocks
```

No SPI timing, codelet timing, framebuffer layout, audio ABI, or scene data changed in this pass.
