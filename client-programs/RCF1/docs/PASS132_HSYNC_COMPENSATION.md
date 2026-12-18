# Pass 132 - conventional-shell HSync compensation

Pass 131 proved that the ordinary Uzebox full-frame custom-mode shell is stable,
but the white 128-pixel diagnostic raster was horizontally displaced and the
line cadence was visibly wrong.

The pass-240-derived mixer still advertises `AUDIO_OUT_HSYNC_CYCLES=224`, which
is the timing contract used by the stock kernel. The RCProAm same-line SPI
arbitration added two pieces to the ordinary (T-clear) `update_sound` path:

- `RCPROAM_FINISH_PAIR[_IDLE]`: 58 cycles
- the T-clear `RCPROAM_VRAM_BEGIN` branch: 2 cycles

The physical HSync rising edge was deliberately left unchanged, but the function
returns 60 cycles later than the stock 224-cycle ABI. Therefore code copied from
a normal Mode23 shell starts both the next HSync and active video 60 cycles late.

This diagnostic pass leaves the mixer byte-for-byte unchanged and compensates
those 60 clocks in the known-good shell:

- entry alignment: `1345 -> 1285` (-60)
- after each `hsync_pulse`: remove `CLR r1 + WAIT 57` (-58)
- renderer pre-pixel filler: `LPM + LPM` -> `LPM + NOP` (-2)

Total correction is exactly 60 clocks. The post-render and row-state cadence is
unchanged, so the HSync-to-HSync scanline length returns to the Mode23 baseline.

This is an isolation step, not the final mixer ABI. The production renderer will
split the stock-kernel `update_sound` ABI from the longer visible-line
`update_sound_rcproam` ABI instead of hiding the difference in mode waits.
