# Pass 128 - deterministic shared-SPI startup and persistent diagnostics

The pass127 hardware report was a brief red flash followed by black.  The stock
`kernel/spiram.s` documentation states that the SD card shares the SPI bus and
must not interfere when SPI RAM is accessed.  The previous smoke test depended
on the bootloader/programmer's final SD chip-select state.

Pass128 establishes the standard Uzebox shared-SPI idle state explicitly:

- SPI-RAM CS PA4 = output/high
- SD-card CS PD6 = output/high
- SPI master enabled at F_CPU/2

The full destructive `SpiRamInit()` 128K sweep is not used by the smoke test.
Instead a minimal probe writes different values to address 0 of bank 0 and bank
1 and reads both back.  This directly verifies the two independent 64K banks
required by the video mode.  The map load immediately overwrites the bank-0
probe cell.

Startup diagnostics are now emitted by `sub_video_mode_rcproam`, not by a one-
time foreground `PORTC` write, so a failure remains visible:

- red: shared-SPI / two-bank probe failed
- green: logical VRAM geometry rejected
- blue: map/cache construction in progress
- diagnostic cleared: raster takeover may begin on the next VSYNC

The diagnostic branch is only taken when no raster takeover is pending, so the
pass126 first-HSync alignment and 1820-cycle steady raster path are unchanged.
