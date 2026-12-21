# List lifecycle and cache transfers in assembly

`ObjectX`, `PlayerRelink`, `ObjectFree` and `NesCache` now use assembly in
both default and TAS builds. Reads, writes, list order, cache mapping and
gameplay rules are unchanged. The faster default pair lookup is retained.

## Changes and contracts

- `ObjectX` tail-jumps to the existing bank-one byte reader, avoiding the
  extra C return after reading the immutable original X coordinate.
- `PlayerRelink` saves only the owner in r16. It retains the original
  X-read/unlink/X-write/Y-write/insert sequence. Both coordinate shifts
  use the high word bit before truncating the result to a byte. Its final
  insertion is a tail call.
- `ObjectFree` retains the owner in r19, which `ObjectUnlink`,
  `NesWriteSlow` and their SPI tail calls preserve. It reads the free head
  after unlinking, writes NEXT, updates cached NES $65, clears the kind,
  then tail-calls `QueueDraw`. The existing C queue helper is explicitly
  exported and marked used for the new assembly caller.
- `NesCache` keeps the load byte in r0. The SPI bulk routines and
  `NesCachePair` preserve that register; bulk transfers also preserve their
  address and buffer arguments. The wrapper advances those arguments
  between reads instead of reloading them, and tail-calls the timer pair
  transfer. Zero-page data, head lists, links, Y and timer transfers retain
  their previous order, lengths and gap handling. Every nonzero load-byte
  value still selects loading, including the final pair's original mode.

| Linked section | Before | After |
| --- | ---: | ---: |
| ObjectX | 12 | 10 |
| PlayerRelink | 82 | 78 |
| ObjectFree | 62 | 40 |
| NesCache | 130 | 118 |

These sections save 40 bytes; other linked layout changes bring the total
flash saving to **42 bytes**. PlayerRelink removes two saved register
bytes, ObjectFree removes five, and NesCache removes one. ObjectX avoids
an additional nested return address. These are local stack-frame changes,
not a measured whole-game stack bound.

## Verification and benchmark

`tools/check_list_lifecycle.py` checks 8,448 AVR cases against retained C
rules: 4,096 relinks, 4,096 free-list operations and all 256 cache mode
bytes. It covers all owner-byte values, word-coordinate edges, and exact
ordered callback arguments. The unlink mock changes the free head so the
test verifies that removal reads it after unlinking. SPI/cache mock
adapters preserve their documented private register contracts.

The short level 9 two-player walking/shooting benchmarks retain **6 missed
frames in 120 cardinal updates** and **4 in 60 diagonal updates**. Average
elapsed cycles improve slightly, from 110,920.13 to 110,881.48 and from
113,503.23 to 113,464.35. Maximum cycles fall from 495,157 to 495,140 and
from 485,903 to 485,593. These include video/audio interrupt and frame
boundary effects; this batch's main gain is space, and long frames remain.

All 52 serialized gameplay fields plus actor/NES/projectile hashes match
throughout those 180 updates. Five complete 128 KiB SPI snapshots match.
All 114 bundled assets and the firmware CRC verify. No full TAS replay or
hardware timing certification was performed for these equivalent changes.

Flash is **61,136 / 61,440 bytes**, leaving **304 free**. Static SRAM
remains **3,881 bytes**, with a **215-byte stack reserve**. No additional
arrays, persistent state, raster changes or protocol changes were added.
UZE SHA-256:
`1caefe7ad09ebb372bfebd7175de17894c3884b997a06d90f495c01ebb6edec7`.

Reports and previous source/firmware are in `build/list-lifecycle/`; traces
are `build/monster-animation/list-lifecycle-after/` and
`list-lifecycle-diagonal-after/`. Every emulator run reuses
`default/cuzebox.exe`. No executable copies were created; uzenet.us is
unchanged.
