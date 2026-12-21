# Lossless level compression and loading progress

Current build: 604,672-byte UZE, faster shared burst decoder and compressed music/routes. See [BURST_ASSETS.md](BURST_ASSETS.md). The measurements below record the preceding compression pass.

The default BL5 build is now **720,384 bytes**, down from **38,704,128**:
a **98.14% reduction**. Level data shrinks from **38,323,426 bytes** to
**376,169**, or **99.02%**. All 354 captured level/exit images remain intact.
There is no change to monster limits, scheduling, collision or gameplay rules.

## Storage and reconstruction

`LVLCMP.DAT` replaces the 101 raw level files in the embedded GAF1 catalog.
The package now contains fourteen assets, including PAUSE.DAT. Raw LVL files
remain development inputs and reference-TAS assets; they are not duplicated
inside the distributed UZE.

Each original level image is 108,225 bytes. Its 64,320-byte scrolling panorama
is derived exactly from its tile bank and tile map, so it is omitted from
storage. The loader reconstructs it with the existing world-rebuild/Stamp
assembly. Every reconstructed panorama matches the original export.

The remaining 43,905 bytes form a compact image. A bounded parent tree shares
unchanged data between rooms and exit variants. A changed image uses literal,
repeated-byte, overlapping backward-copy and unchanged-skip commands. This
combines shared templates, sparse differences and LZ/RLE compression. Parents
precede children on disk to reduce backward FAT seeks, without padding every
stream to a sector.

GLZ1 has a 512-byte room directory, eight-byte image records (parent, stream
offset and original image CRC), compact variant-selection records and the
compressed streams. Only 511 final guard bytes support complete reader
refills. Index records run in reverse topological order, so child-to-parent
discovery and parent-to-child payload decoding both seek forward. A load-cost
search shortens dependency paths within the original payload budget. The
current ROM has 354 images, at most 24 variants per room and an actual maximum
chain of eight images; the decoder bounds chains at sixteen.
These are asset-format bounds, not reductions in engine or NES actor limits.

The AVR decoder writes directly into the existing 128 KiB SPI RAM map. Compact
positions below 16,384 use bank zero; the remainder maps to bank one at
position minus 1,216. An inactive-renderer buffer supplies compressed input;
the parent chain, preserved cooldowns and checksum also use that workspace.
No permanent SRAM buffer or larger SPI RAM device is needed.

After rebuilding the panorama, the loader computes the CRC of the complete
108,225-byte image and checks the original stored CRC before applying retained
room state. The original menu-clock/cooldown preservation and the hero CRC
extension used for join selection remain unchanged. A corrupted literal is
rejected with level-data error 5 before gameplay resumes.

## Progress display and loading time

Loading shows one physical scanline: white with red progress. It uses the last
32 bytes of the borrowed pair-LUT scratch, leaving Stamp's live scratch alone.
No sprites, SPI rendering, extra SRAM or per-gameplay-frame work are added.
The SRAM-only error renderer supports this single-row mode; text stays white.
Its colour-tag work is balanced with shorter row waits, retaining 1,820-cycle
spacing between text scanlines. The gameplay raster and SPI timing are intact.

The bar covers delta reconstruction, panorama generation, CRC and world-asset
loading. A short final blank remains for character loading and preparing the
initial camera. The bar is disabled before HeroesLoad remounts the SD card:
BL5 temporarily uses a full-height blank during card initialization, which
must not reinterpret the one-row progress buffer as a full screen.

The initial compression pass measured twelve paired CUzeBox world-load cases,
including retained state, late rooms and requested-CRC joins:

| World-loader time | Previous raw files | Compressed archive |
| --- | ---: | ---: |
| Minimum | 1.584 s | 2.504 s |
| Average | 3.200 s | 2.960 s |
| Maximum | 5.042 s | 3.785 s |

The subsequent no-growth loading optimization reduces the average world-loader
time from 2.960 to 2.371 seconds and the slowest tested case from 3.785 to
2.941 seconds, with an unchanged 720,384-byte UZE. See [LOAD_SPEED.md](LOAD_SPEED.md)
for current measurements and checks.

In the initial pass, some early rooms take longer; fewer seeks through the large old UZE help late
rooms. These measurements include SD initialization, CRC, speech and music,
but exclude the later GUI/character setup. They are emulator measurements;
physical SD-card timing may differ. The initial reconstruction stage alone spanned
0.698..2.874 seconds across all 354 images.

## Fitting the loader in flash

Flash is **61,436 / 61,440 bytes**, leaving **four bytes**. This is a net
increase of 48 bytes over the preceding build, including the progress raster.
Static SRAM remains **3,883 bytes**, with a **213-byte stack reserve**.

Space comes from equivalent cold-path changes rather than gameplay cuts:

- GUI tile/map transfers and pause-number formatting use assembly. They reuse
  the raw SPI primitives' documented preserved registers and the existing
  exact divide-by-ten routine.
- Frontend, hero, pause and GUI transfers use proven bank bounds instead of
  unnecessary wide address arithmetic. The frontend exporter checks its
  record/tile-bank assumptions.
- Rank-screen health uses the existing character/rank-aware HealthLimit
  assembly. All four characters and valid ranks retain their existing values.
- Sprite hurt-colour selection uses a constant nibble shift. Completed sprite
  and HUD comparisons include distinct hurt colours for both players.
- Default fixed-size readers check every required read instead of separately
  rejecting extra trailing bytes. Hero signature/payload CRC validation stays;
  truncated inputs still fail their required reads. The TAS path keeps its
  previous size checks.

## Verification

- All 354 images were reconstructed by the actual AVR loader and compared
  byte-for-byte with the raw packs: **38,311,650 SPI bytes**. The final archive
  was also parsed and reconstructed independently, including every panorama.
- All **1,507,328** phase/seed combinations across randomized-exit rooms match
  the raw directories. An AVR test checks all 256 byte values for divisors
  1..24, exercising the production byte-modulo call.
- Twelve complete old/new world-loader comparisons match the entire 128 KiB
  SPI image and asset CRC, music, start position and marker fields. They cover
  retained menu clock/cooldowns, phase selection and requested join CRCs.
- GUI helpers pass 768 guarded transfer cases, including bank crossings and
  word-address wrap. Pause formatting passes 4,096 guarded cases.
- Sixteen completed sprite/HUD comparisons match, including clipped offsets,
  both players, projectiles and hurt-colour nibbles. The final decoder and
  compositor input sections remain identical to those verified images; final
  UI-handoff changes were rechecked with the complete loaders and boot flow.
- The single-file BL5 test covers title, gameplay, palette, pause/restore,
  route loading, attract demo, a late level and the missing-bootloader message.
  No loose DAT files are available in that test's SD root.
- The progress capture contains exactly one nonblack scanline, with both red
  and white. Error-screen scanlines retain 1,820-cycle spacing.
- All 52 gameplay fields and actor/NES/projectile hashes match over 120 paired
  level-9 two-player updates, with three complete SPI snapshots. The fixture
  pins the initial simulation frame to 64 so different loading durations do
  not change the initial arbitrary phase. Both builds record **five partial
  misses and zero black frames**; partial handoffs still count as misses.
- Fifteen protected TAS C sections are byte-identical, including LoadWorld,
  HeroesLoad, rendering, pause and route code. Default non-BL5 TAS builds keep
  the raw reference files. No full TAS movie replay or live network pair was
  run for this storage change.
- All fourteen packaged assets, PAUSE.DAT and the firmware CRC verify.

The isolated decoder's minimum untouched stack guard is 76 bytes; complete
world and pause fixtures also retain their guards. These are fixture bounds,
not a whole-game stack certification. Every emulator run reused the existing
default/cuzebox.exe; no executable copies were made. This build is local;
uzenet.us is unchanged.

Reports, captures and saved baseline sources are in `build/level-compression/`.
`tools/level_compression.py` rebuilds the archive when level/hero inputs change;
its host dependencies include NumPy and the existing image-export tools.

Initial compression-pass UZE SHA-256:
`0220b07d72fa0ef58d73546d3def03bb6f3804d99924c2ad766a4dbb766c35ee`.
The latest no-growth archive and its hash are documented in LOAD_SPEED.md.
