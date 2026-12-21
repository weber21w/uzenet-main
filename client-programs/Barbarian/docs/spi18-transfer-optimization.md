# SPI transfer overhead and release controls

Candidate ROM: `59a50362794bcbef576744159e7a91ed74571ed67fea61101517f295fa66eacd`.

The offline BTN_Y boss shortcut is removed from the frontend and build configuration.
B and Y both reach the existing canonical fire input during gameplay. Y retains
its menu Back behavior. The manifest records `test_shortcut: false`.

## Assembly change

`BarbGraphicsRead` and `BarbGraphicsWrite` inline the existing raster exclusion
guard, use the nonzero byte count as `walk_busy`, and tail-jump to the proven
stock SPI transfer routines. Those routines release `walk_busy` after raising
chip select, before returning. The flag is a nonzero boolean; it need not equal
one. Audio's existing redundant releases remain valid.

Command, address, and payload loops retain the hardware-working timing:
at least 18 clocks between SPI writes and 17 clocks from write to read.
The guard and scanout remain interrupt-enabled; no interrupt masking was added.

Linked instruction comparisons against `build/spi18-opt-before` cover every
length from 1 through 255, both transfer directions, and three raster guard
paths: 1,530 cases, each saving exactly 16 clocks per graphics transfer.
That is about 0.559 microseconds per call at 28.63636 MHz. Relative to the older
unsafe transfer implementation, a read is now three clocks cheaper; a write of
N bytes costs N minus four extra clocks. This recovers most of the added
foreground transfer overhead in the previously measured workloads.

These are transfer instruction savings, not a whole-frame speed guarantee.
A short native emulator sample with music and both effect lanes running measured
17.87 ms average / 18.80 ms maximum for eight composed moving-fighter frames,
and 31.10 ms average / 65.55 ms maximum for twelve scrolling frames. Raster
preemption and SD/music service affect these timings. Scrolling still exceeds
the 20 ms target. Both samples recorded zero music or effect underruns.

## Verification

- 155 linked SPI cases preserve transfer timing and initialization modes.
- 1,800 graphics burst cases include 780 synthetic raster/interrupt cases and
  verify memory, payload, ABI, and the busy flag throughout the transfer.
- Native title, fight, and foreground sync captures have only 1,820/910-clock
  periods and expected 136/68/774-clock low widths.
- Scanout checks preserve pixels and the actual 258-clock HSYNC wrapper.
- Sync-slot checks cover 3,640 phases and 300 UART tail cases.
- Native 128 KiB SPI RAM startup matches every resident asset byte.
- Native controls confirm Y stays in the ordinary fight; canonical input and
  bell cadence checks pass. All 24 effect decoders match their sample oracle.
- All 107 source PNG hashes match the snapshot before this task.

The consolidated current-ROM report is `build/spi18-opt-validation.json`.
Flash usage is 61,372 of 61,440 bytes; static SRAM is 3,603 of 4,096 bytes.
