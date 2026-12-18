# Pass154 - HSync absolute-call range fix

Pass153 fixed the hot-renderer RCALL, but the larger sprite-capable mode also pushed `hsync_pulse` outside AVR RCALL range. Pass154 changes both active `rcall hsync_pulse` sites to absolute `call hsync_pulse`.

Timing:
- Visible scanline: CALL is +1 clock, so the sprite-path wait is 34 -> 33.
- Frame end: `nop` + `rcall` was 4 clocks; a single `call` is also 4 clocks.

The screen-space bouncing car remains 16x16, moving at 1 pixel/frame within x=0..224, y=0..208.
