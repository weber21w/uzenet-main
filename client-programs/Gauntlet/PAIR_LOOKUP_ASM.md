# Faster pair encoding in sprite composition

The default build now uses the existing 256-entry `pair_encode` codec
table in flash. Its arithmetic replacement had saved flash earlier;
with a little space available, the lookup makes a better speed trade.
The exact table values and resulting pixels are unchanged.

`ComposeHeroRow` inlines the five-instruction lookup: two address loads,
an add/ADC, then LPM. This takes seven cycles and avoids a call/return
for each composed pixel pair. The shared `PairEncodeR22` entry uses the
same lookup for other callers. TAS compatibility retains the previous
arithmetic encoder and compositor call sequence.

`Gauntlet.c` marks the existing PROGMEM table used and exports its symbol
only in the default build. There is no runtime table construction, SPI
lookup or new RAM allocation. The normal AVR zero-register contract holds.

## Short level 9 benchmark

Two players walking and shooting, reusing `default/cuzebox.exe`:

| Run | Before | After |
| --- | ---: | ---: |
| Cardinal, 120 updates: missed frames | 10 | 6 |
| Cardinal: average elapsed cycles/update | 126,120.98 | 110,920.13 |
| Cardinal: maximum elapsed cycles | 498,320 | 495,157 |
| Diagonal, 60 updates: missed frames | 4 | 4 |
| Diagonal: average elapsed cycles/update | 117,018.37 | 113,503.23 |
| Diagonal: maximum elapsed cycles | 489,222 | 485,903 |

Average elapsed time improves **12.05%** and **3.00%**. These numbers
include video/audio interrupts and frame-boundary effects; avoiding four
missed deadlines contributes to the cardinal result. They are not isolated
CPU savings percentages, and long frames remain.

Sixteen production drawing comparisons save **1,986..4,489 elapsed cycles**
per draw, averaging **3,485.75**. Sprite pixels, HUD pixels and packed cell
descriptors match in every case. The isolated fixture's untouched stack
guard improves from 137 to 139 bytes because of the inlined lookup; this
is not a whole-game stack bound.

## Validation and footprint

- `tools/check_pair_lookup.py`: all 256 codec inputs against both the table
  and retained arithmetic assembly, plus 16,384 guarded composed rows.
  Covers all fine X offsets, four flash values including enabled black,
  four/eight source pairs, skipped/exhausted slots and an unaligned row base.
- `check_sprite_equivalence.py build/pair-lookup/before`: 16 production
  comparisons with one/two players, all fine offsets, poses, arrows and
  alternating demon shots, including HUD overflow digits.
- All 52 serialized gameplay fields plus actor/NES/projectile hashes match
  on all 180 benchmark updates. Five full 128 KiB SPI snapshots match.
- Under TAS compatibility, the assembled compositor and encoder retain
  their prior instruction bytes (196 and 62 bytes). No full TAS replay
  was performed for this equivalent optimization.
- All 114 bundled assets and the firmware CRC verify.

Flash rises by **212 bytes** to **61,178 / 61,440**, leaving **262 free**.
Static SRAM remains **3,881 bytes**, with a **215-byte stack reserve**.
UZE SHA-256:
`11ab1fccd0d34e9727849c16df3d55c7032562e8fb000bdc3722f1cf1ce192d0`.

Reports and previous source/firmware are in `build/pair-lookup/`; gameplay
traces are `build/monster-animation/pair-lookup-after/` and
`pair-lookup-diagonal-after/`. All emulator runs use the same executable;
no new executable copies were created. uzenet.us is unchanged.

## Rejected timer-write prototype

A separate prototype recorded old nonzero timer bounds while loading and
limited the subsequent SPI write to the union with current nonzero bounds.
It saved only 174 average elapsed cycles in the short cardinal test,
without reducing missed frames, for 256 extra flash bytes and two RAM bytes.
It was reverted in favor of the better measured pair lookup trade.

Its source, firmware and exploratory report remain in
`build/timer-window/rejected/`. That prototype received a benchmark and
state comparison, not exhaustive correctness or SPI timing validation.
No timer-window implementation, globals or protocol changes remain in the
default source/build.
