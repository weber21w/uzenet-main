# Burst loading and compressed music/routes

Later foreground optimization: flash is now 61,406 bytes. See [HOT_PATH_ASM.md](HOT_PATH_ASM.md). The loading measurements below describe the preceding build.

The local default UZE is **604,672 bytes**, down from **720,384**: **115,712
bytes saved (16.1%)**. Flash is **61,412 / 61,440**, leaving **28 bytes**,
compared with 61,436 before. Static SRAM remains **3,883 bytes**, with a
**213-byte stack reserve**. No gameplay rule or NES actor limit changes.

## Shared decoder

The GLZ decoder opens a sequential SPI write for literal, repeated-byte and
zero-root skip commands. It closes that transaction before refilling from SD
or crossing compact position 16,384 into the region after the omitted world
panorama. Backreferences retain ordered byte reads/writes, including overlaps.
Kernel SPI transfer delays, interrupt masking and the gameplay raster are
unchanged. The existing one-scanline white/red loading bar remains in use.

`PackedAsset` is a second entry into the same decoder, with a linear SPI bank,
start address and output size. It checks token bounds against the asset range
and rejects references before its output start. It supports both route images
in bank zero and music at its existing bank-one address. There is no permanent
buffer allocation or larger SPI RAM requirement.

`MUSCMP.DAT` replaces six embedded music files. A seven-slot offset directory
covers track IDs 4..10, with the unused ID 8 left empty. Each stream reconstructs
the entire original 11,670-byte score image, including its intro, loop and zero
padding. `ROUTCMP.DAT` retains the original route edge directory and five
castle templates, compressing each template body independently. The original
route-history records and all visited-path tile variants reconstruct unchanged.
The source MUSxx.DAT and ROUTES.DAT files remain reference inputs on the host;
they are not duplicated inside the default UZE.

| Asset storage | Before | After |
| --- | ---: | ---: |
| Six gameplay scores | 70,020 B | 15,348 B |
| Route archive | 94,977 B | 34,811 B |

Each compressed stream has a length and CRC16. The loader checks those input
bytes with the existing streaming CRC helper before decoding, then seeks back
to decode them. A 511-byte final guard permits complete decoder-buffer refills.
Corrupted music and route streams are rejected before modifying their SPI
output. World images retain the additional original full-image CRC check.
The default single-file bundle contains **nine assets**, including PAUSE.DAT.

## Assembly and fitting in flash

The parent-chain reader, default route loader, GUI asset loader and error-text
renderer now use assembly. The route loader retains original edge lookup,
visited-history updates and variant selection. Error text uses a precomputed
pair of word offsets for each code, retaining every message including
`ERR BOOTLOADER REQUIRED`. The palette-construction assembly trial was larger
and was discarded; hero palette rules and code remain in their prior form.

The default ABI helpers borrow the existing inactive renderer workspace.
Compile-time checks pin the 41-byte BL5 filesystem structure and its file-size
field offset. No runtime gameplay workspace layout changes. All cycle-counted
assembly calls still use fixed-raster-calls.h.

## Loading measurements

Twelve paired CUzeBox world-loader cases compare the immediately preceding
compressed build with this build:

| World loader | Before | After |
| --- | ---: | ---: |
| Minimum | 2.090 s | 1.905 s |
| Average | 2.367 s | 2.187 s |
| Maximum | 2.929 s | 2.734 s |

Average world loading improves **7.6%**, saving about **0.18 seconds**. Across
all 354 selected images, the reconstruction stage averages **1.002 seconds**,
down from **1.191 seconds**, and its maximum drops from **2.000 to 1.731 seconds**.
These gains combine burst writes with the smaller package and different SD
traversals; they are not an isolated SPI-only measurement.

There is a small storage/time tradeoff for the route archive: fifteen route
history cases average **0.841 seconds**, compared with **0.737 seconds** raw,
about **0.10 seconds longer**. The extra checksum/read pass and decoding still
cost more than the raw route transfer in this fixture. A future one-pass
checksum decoder could remove that second compressed read without dropping
integrity checks.

Measurements use emulated cycles, not desktop elapsed time. World-loader
measurements include SD initialization, reconstruction, CRC, speech and music;
they exclude subsequent GUI/hero setup and initial camera preparation. Physical
SD-card timing has not been measured. Existing screen fades are unchanged.

## Verification

- All 354 images pass actual AVR reconstruction against the raw reference:
  **38,311,650 SPI bytes** compared, with ABI and stack guards.
- Twelve complete paired world loads match all 128 KiB of SPI RAM and retained
  cooldown/menu state, asset CRC, music, start position and marker. Requested
  join-CRC selection is covered; no live networking pair was run.
- All six music tracks match their complete raw images with output guards.
- Fifteen paired route-history cases cover all five castles with empty, mixed
  and full visited histories. Entire SPI images and loaded route video match.
- Both GUI destinations match the previous loader. All 256 error-code inputs
  produce identical 256-byte error-screen buffers, including out-of-range codes.
- Deliberately damaged compressed music/routes leave the SPI output unchanged
  and return an error. A damaged level still reaches data error 5 before play.
- Single-file BL5 checks pass title, gameplay/palette, pause/restore, route,
  attract demo, late-level loading and the missing-bootloader message.
- A short level-9 two-player walking/firing comparison matches all 52 state
  fields across 60 updates and two full SPI snapshots. Both builds record three
  partial misses and zero black frames, with a maximum update of 504,517 cycles.
  This pass improves loading; it does not claim fewer gameplay frame misses.
- Fifteen protected raw TAS C sections remain byte-identical. Default TAS builds
  keep their raw reference assets and C loaders. No full movie replay was run.

The isolated minimum untouched stack guards are 66 bytes for image decoding,
70 for complete world loading and 65 for the screen/asset call fixture. These
are fixture bounds, not a whole-game stack certification. Every test reused
default/cuzebox.exe; no emulator executable copies were created.

During validation the disk filled. Temporary compiler dumps/search scratch
were removed, and several existing Gauntlet baseline/trace files received
transparent NTFS compression. Their contents and TAS evidence were retained.
No other project's emulator was stopped.

Current reports and saved baseline: `build/burst-assets/`.
Export: `tools/compress_screen_assets.py`.
Checks: `tools/check_packed_levels.py`, `tools/check_packed_world.py`,
`tools/check_packed_assets.py`, `tools/check_asset_crc.py`, `tools/check_bl5.py`.
Summary: `tools/report_burst_assets.py`.

The build is local; uzenet.us has not been updated.
UZE SHA-256:
`ab090531a33196671058e48d4b6e4162d47c80f0927e401cd143127938c14315`.
