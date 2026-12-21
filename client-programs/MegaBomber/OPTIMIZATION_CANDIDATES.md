# Remaining optimization candidates

Recorded October 8, 2026 after inspecting the current source and the saved
`default/moving-blast-final-release.log`.

These are candidates from source inspection, not implemented changes or measured
new savings. The budgets below come from the saved build log, not a fresh build.

## Performance candidates

### Completed: bot navigation and scoring cleanup (October 8, 2026)

Removed the blanket shelter hold, made short branches and two-step pickups
competitive, corrected arrival-heading and WAIT checks, and moved route noise
to one calculation per direction. Search expansions and persistent AI RAM are
unchanged. Fresh GCC7 IGLOO builds save 120 bytes (MIDI) / 38 bytes (ADPCM4).
See `BOT_NAVIGATION_IMPROVEMENTS.txt` for behavioral tests and limitations.
Runtime cycle improvement has not been measured.

### Completed: isolate portal renderer temporaries (October 8, 2026)

`SlowBlitSprite()` is now explicitly out of line only for MAP5 and enabled
MAP20 portals. GCC 7.3 comparison builds reduce MAP5 `ProcessSprites()`'s
local stack allocation from 25 to 5 bytes in both audio editions. This is
the caller's local frame, not a claim of 20 bytes saved at every call depth.
ADPCM4 program size falls by 76 bytes; MIDI program size is unchanged.
See `PORTAL_OPTIMIZATION_RESULTS.txt` for measurements and validation limits.

The signed source-stride experiment was discarded: it increased the caller's
local stack frame from 25 to 28 bytes without reducing the linked MIDI image.
Pixel-loop specialization and frame-time measurement remain candidates below.

### Sprite RAM-tile lookup

`kernel/videoMode3/videoMode3.c`, `RamTileForAddr()` (around line 427), searches
the restore list for every sprite component. It already uses the PASS368
out-of-line pointer-walk optimization, but the search remains linear.

Investigate a small address-to-slot lookup cache to reduce repeated searches.
Measure its RAM and flash cost as well as frame-time improvement. Preserve the
current interrupt-safety rule: sprite preparation must keep logical VRAM intact
and publish only completed RAM tiles.

### Portal sprite rendering

`kernel/videoMode3/videoMode3.c`, `SlowBlitSprite()` (around line 460), handles
direct-color portal overlays for map 5 and enabled map 20 portals. Its inner
pixel loop checks horizontal flipping on every pixel.

Investigate selecting flipped/unflipped loops once per sprite component.
Compare generated code and emulator timings: loop duplication may improve speed
while increasing flash use, and the compiler may already remove some overhead.
Verify clipping, transparency, and both flip directions.

## Flash candidates

- Selectively share repeated routines where AVR/LTO output shows actual code
  duplication. Measure each change across both audio editions and affected maps.
- Investigate duplicate map tiles, especially on maps that need headroom.
  Remapping must preserve gameplay's tile-number ranges and animation ordering.
  PASS364 reported map 16 had 17 duplicate tiles (1,088 raw bytes), but that old
  count needs rechecking against current assets; it is not a current savings
  estimate.

## Saved release flash budgets

Each map has a 61,440-byte program limit.

| Edition | Map | Stage | Program bytes | Free bytes |
| --- | --- | --- | ---: | ---: |
| MIDI | 2 | IGLOO | 61,222 | 218 |
| MIDI | 5 | SANDMAN | 60,796 | 644 |
| MIDI | 4 | MANIC MINECART | 60,628 | 812 |
| MIDI | 16 | | 60,420 | 1,020 |
| MIDI | 17 | | 60,284 | 1,156 |
| MIDI | 27 | SOUTH POLE | 59,956 | 1,484 |
| ADPCM4 | 2 | IGLOO | 58,658 | 2,782 |

The saved release is much tighter than the older PASS364/PASS368/PASS369 notes
suggest. Do not use their several-kilobyte headroom figures for current planning.

## Recommended order

1. Establish fresh build sizes and frame-time baselines.
2. Prioritize IGLOO-specific flash compaction for space and sprite lookup for
   performance, subject to RAM headroom.
3. Measure portal-loop specialization before retaining it.
4. Validate affected maps in both audio editions, including foreground overlap
   and heavy sprite scenes. Keep the existing cycle-counted assembly protections.

Older emulator results in PASS368 identify HIDE SEEK BOOM and SOUTH POLE as
remaining performance trouble spots, but those measurements predate later edits
and should be repeated before claiming current frame-time gains.
