# EX SPI framebuffer experiment

This is an opt-in prototype. The normal Standard and EX builds retain the SRAM
front buffer. The SPI prototype saves SRAM but reduces gameplay frame rate, so
it is not the default and has not been published.

Build from `default/` with the usual AVR toolchain:

```sh
make BUILD_EX=1 WITH_SPI_VIDEO=1 WITH_ATTRACT_DEMOS=0 all
```

Attract demos must currently be disabled to fit the 60 KiB application limit.
The standard `make` command builds the normal variants again. The saved
experimental ROM and ELF are in `default/spi-video-prototype/`.

## Storage and scheduling

- Keep the 1,024-byte vertical drawing buffer in internal SRAM.
- Replace the internal front buffer with two 1,024-byte SPI frames at page zero
  addresses `0x8000` and `0x8400`, plus 49 bytes of internal scanline staging.
- Convert one logical row during its first physical scanline. During the second,
  upload that row and fetch the next displayed row, using the existing gaps
  between pixel outputs. Pixel outputs remain 11 CPU cycles apart.
- Swap external frames only after a completed upload. Gameplay can update while
  an upload is pending; drawing waits before touching the work buffer again.
- Video owns the SPI bus throughout active scanout. Foreground SPI operations
  retry if a video epoch interrupts the transaction. PVS generation therefore
  uses individually restartable writes instead of an open multi-chunk transfer.
- MIDI stays MIDI. A 128-byte ring supplies the existing mixer; foreground code
  refills it through guarded 16-byte reads, including on over-budget frames.
  The prototype enables the kernel's music-stall counter for validation.

SPI video starts after SD/music loading, so the initial loading interval is
black and the credits appear afterward. This build requires functioning SPI
RAM; it has no SRAM display fallback. COTD does not use the stock front-only
`ClearDisplayBuffer` API, and the prototype deliberately does not export it.
Shared kernel sources are unchanged; the game-local generator and wrapper
select the experimental scanout.

## Measurements

The fixed-seed, 180-update tests use CPU cycles, not debugger frame counts.
The control uses the same EX settings with attract demos disabled and the
same per-frame music refill fix.

| Scene | SRAM front buffer | SPI front buffer |
|---|---:|---:|
| Stationary | 24.57 FPS | 20.02 FPS |
| Turning | 29.04 FPS | 27.51 FPS |
| Firing | 26.75 FPS | 20.02 FPS |

The upload handoff adds waiting when drawing finishes between scanouts.
Moving the byte transfers into pixel gaps does not eliminate that synchronization
cost. The prototype saves approximately 0.8 KiB of static SRAM after enlarging
the music ring and accounting for alignment and bookkeeping.

The prototype uses 2,901 bytes of static SRAM and 61,394 bytes of flash. The
matching no-attract control uses 3,722 bytes of SRAM; the normal EX build with
attract demos uses 3,728 bytes. Only 46 bytes of application flash remain in
the prototype.

Validation commands (under Linux/WSL, with the existing emulator):

```sh
python3 Tools/probe_spi_video.py default/spi-video-prototype
python3 Tools/benchmark_pacing.py default/spi-video-prototype --music-loop
```

The probe checks all captured valid scanlines for the 1,820-cycle cadence.
The benchmark checks front-buffer bytes against a reference transpose, music
bytes against the bundled data, unchanged PVS data, and the music-stall counter.
Results and screenshots are saved beside the test ROM. Hardware timing and
audio quality still need physical-console validation.

Two normal emulator instances passed 600 matching gameplay updates against
the deployed `uzenet.us` server, using the bundled music and no standalone DAT.
Evidence: `default/network-live/20261023-192815/result.json`.
Tested prototype SHA-256:
`2ff5d8550b0f110e54b3aba00c8a7e60c6c3d2dd911097cd8fb2fd9b7dc7597d`.
The extended playback test also completed a music loop with zero mixer stalls.
Benchmark evidence: `default/spi-video-prototype/result.json`.

The existing `Tools/test_spi_pvs.py` source audit is stale: it expects an older
`Pvs_GenerateFull`/single-record-write implementation and fails its first exact
source-string assertion. This experiment does not change `Pvs.c`. The emulator
comparison instead verifies identical generated PVS bytes between the control
and prototype, and checks that gameplay leaves them unchanged.
