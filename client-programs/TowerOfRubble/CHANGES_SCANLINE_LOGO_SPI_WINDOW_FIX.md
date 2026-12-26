# Scanline mixer logo / flash fix

- Restored the seven D3thAdd3r logo map/tile pairs as `TOWERUBL.DAT` resources instead of compiling them into AVR flash.
- Removed the flash logo includes that caused the EX link to overflow by about 7 KiB.
- Removed the unavailable `FillVram()` call; the intro uses `ClearVram()` and Mode-3 RAM tiles as the original external-resource renderer did.
- Restored normal generated frame-4/frame-5 `.inc` arrays so `dconvert` can parse them. The previous alias form triggered `Conversion failed ... da-logo-f4.inc`.
- Added `TorSpiRamReadWindowed()`: foreground logo reads wait for `SpiRamAdpcmWaitSpiRamWindow()` and transfer at most 32 bytes per burst. This keeps each transaction inside the two audio-SPI-free HSync phases.
- Intro audio remains continuous while the logo is loaded from SPI RAM; no foreground operation pauses or aborts the scanline producer.

## Additional flash recovery

- Compacted the generic range-safe phase dispatch table from 16 duplicated
  absolute JMP entries to 8 rotated absolute JMP entries.
- GPIOR2 still exposes the same 4-bit scanline epoch and the low-three-bit
  scheduler phase; the dispatcher masks the advanced epoch before indexing.
- Dispatch timing is unchanged, so the mixer remains 224 HSync cycles.
- Saves 32 bytes of AVR flash.
