# Faster level loading with no file growth

Current build: 604,672-byte UZE, faster shared burst decoder and compressed music/routes. See [BURST_ASSETS.md](BURST_ASSETS.md). The measurements below record the preceding compression pass.

The UZE remains **720,384 bytes**. LVLCMP.DAT is **376,169 bytes**, three
bytes smaller than the initial compressed archive. The complete 61,436-byte
firmware is byte-for-byte identical to the preceding build. Flash remains
61,436 / 61,440; static SRAM remains 3,883 bytes, leaving 213 for the stack.
Gameplay, TAS behavior, sprite composition and the one-scanline white/red
loading progress renderer have no code changes.

## Changes

GLZ1 index records now use reverse topological node numbers. Discovering a
selected image's parents therefore seeks forward through the index. Compressed
payloads retain parent-before-child order, so decoding also seeks forward.
This removes backward FAT traversal during chain discovery without adding any
bytes or changing the AVR decoder. Room metadata remaps node IDs while
retaining the exact original variant ordering and asset CRCs.

The exporter searches each image's original ancestors, including the zero
root, and evaluates the resulting compressed stream. A planning score includes
SD bytes, emitted SPI bytes, extra SPI reads for backreferences and command
work. It evaluates complete paths and their descendant counts rather than
only each edge. Shortcuts that save storage can fund useful larger edges, but
the final payload must stay within its original byte budget. These are offline
heuristics, not a claim of a globally optimal tree or exact cycle estimates.

The selected 75 shortcuts reduce average dependency depth from 7.186 to 4.003
images and maximum depth from 15 to 8. Average compressed input per load drops
from 24,808 to 18,517 bytes. All 354 images, randomized exit variants and original
image checksums remain available. The on-device depth bound stays sixteen.

The default `--load-growth` budget is zero. The optional exporter flag permits
a specified extra byte budget for future experiments; no extra bytes are
allowed in the current build. The archive format and runtime SRAM layout are
unchanged. No new executable or emulator copies are required.

## Measured loading time

Twelve paired CUzeBox world-loader calls use the immediately preceding
compressed build and the new archive:

| World loader | Before | After |
| --- | ---: | ---: |
| Minimum | 2.504 s | 2.090 s |
| Average | 2.960 s | 2.371 s |
| Maximum | 3.785 s | 2.941 s |

The average improves **19.9%**, saving 0.589 seconds. The slowest tested case
improves **22.3%**. Every tested case improves; the range is approximately
9.4% to 39.4%. Reordering the index alone saved about 82 ms on average in a
separate twelve-case comparison, at the same file size.

These world-loader timings include SD initialization, panorama reconstruction,
whole-image CRC, speech and music. They exclude the later GUI/hero load and
initial camera preparation. They are emulated-cycle measurements; physical
SD-card timing has not been measured.

Across all 354 AVR image loads, reconstruction averages **1.191 seconds**,
compared with **1.910 seconds** in the previous full decoder suite. Maximum
reconstruction decreases from **2.874 to 2.000 seconds**. This isolates the
PackedLoad image reconstruction rather than the entire level transition.

## Verification and reproduction

- All 354 images pass independent serialized-archive reconstruction, including
  regenerated panoramas, original CRCs and remapped room references. All
  1,507,328 selector phase/seed cases retain the original variant choices.
- The actual AVR loader reproduces all 354 original images: 38,311,650 compared
  SPI bytes. ABI checks, r1, stack-pointer restoration and stack guards pass;
  the isolated minimum untouched stack guard is 78 bytes.
- Twelve complete old/new world loads match all 128 KiB of SPI RAM and retained
  cooldowns/menu clock, selected asset CRC, music, player start and marker.
  Requested-CRC joins are included; no live networking session was tested.
- Deliberately corrupting a literal still produces level-data error 5 before
  gameplay resumes. The corruption fixture now resolves the level's node
  through room metadata rather than assuming node zero.
- All fourteen embedded assets, PAUSE.DAT and the firmware CRC verify. These
  emulator fixtures load the single UZE without loose SD DAT assets.
- The complete application binary matches the preceding build, so this pass
  does not repeat gameplay or raster benchmarks. The assets were checked
  directly instead. All emulator runs reuse default/cuzebox.exe.

`tools/level_compression.py` generates the archive. Its candidate-score cache
is tied to the full compact-image signature, source parent tree and cost-model
version. Deleting `build/level-compression/load-candidates.json` repeats the
cold ancestor search; it does not change the archive's intended output.

`tools/check_level_archive.py` validates serialized GLZ1 independently.
`tools/check_packed_levels.py` exercises every image on AVR.
`tools/check_packed_world.py --before build/load-speed/before --report
build/load-speed/world.json` compares the complete loaders.
`tools/report_load_speed.py` consolidates these checks and packaged assets.

Reports and the saved baseline are in `build/load-speed/`; the detailed
compression-format reference is [LEVEL_COMPRESSION.md](LEVEL_COMPRESSION.md).
This build is local; uzenet.us has not been updated.

UZE SHA-256:
`534dac181177d6b076d3ed2ac6cda4fa2ac45d71344674df37d464d665beee83`.
