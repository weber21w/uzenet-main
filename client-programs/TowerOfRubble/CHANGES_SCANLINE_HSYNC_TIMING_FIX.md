# Scanline HSync timing fix

Hardware symptom: video became horizontally wavy only while sampled audio was active, while audio itself sounded correct.

Root cause: after the mixer was compacted by factoring UART service into shared RCALL routines, the active music SPI refill paths retained padding sized for the old inline UART code. Their post-edge workers were therefore longer than the idle paths:

- phase 0 active: 46 cycles vs 41 idle
- phase 1 active: 47 cycles vs 41 idle

That made `update_sound` return 5 or 6 cycles late on music refill scanlines and shifted the following Mode 3 renderer horizontally.

Fix:

- phase 0 active padding: 15 -> 10 cycles
- phase 1 active padding: 12 -> 6 cycles
- keep all phase workers at 41 post-edge cycles
- add one common NOP after the shared render/output RCALL, restoring that slot from 36 to 37 cycles

The normal HSync contract is again exactly:

    32 dispatch + 95 pre-edge + 2 SBI + 37 render + 41 worker + 17 restore = 224 cycles

The ADPCM page LUT, SPI cadence, sample math, four-byte compressed queue, and 82-cycle pre/post-EQ path are unchanged.
