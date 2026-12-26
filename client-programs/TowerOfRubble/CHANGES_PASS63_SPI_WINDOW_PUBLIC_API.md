# Pass 63 SPI-window public API fix

## Build fix

`TowerOfRubble.c` no longer accesses `spiram_adpcm_spi_enabled` directly from
`TorSpiRamReadWindowed()`. That flag is defined inside the scanline ADPCM control
module but was not part of the public header, so the EX build failed with:

```text
error: 'spiram_adpcm_spi_enabled' undeclared
```

The foreground logo reader now uses the already exported mixer control API:

- `TorAdpcmPauseScanlineSpi()` before each bounded SPI-RAM read burst
- `TorAdpcmResumeScanlineSpi()` after the burst completes

This preserves the intended synchronization while keeping mixer internals out of
the main game source.

## Audio behavior

The 32-byte foreground read limit and `SpiRamAdpcmWaitSpiRamWindow()` scheduling
remain unchanged. The logo animation still waits for a scanline-safe window, then
runs a short bounded SPI-RAM transaction that should complete before the mixer
needs foreground ownership again.
