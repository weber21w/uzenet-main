# Fewer SPI transfers in monster movement

The default build now caches a wall-bitmap byte during each `MoveMask`
call, skips perimeter probes that cannot add a blocked direction, and
combines adjacent occupancy writes. A redundant C collision wrapper has
also been replaced by a small assembly interaction dispatcher.

## Changes

- `MoveMask` keeps its last bitmap offset/value in r8/r9. Coordinates
  passed to its terrain probe are masked to 0..63, so the bitmap offset
  is 0..127 and 255 is a safe initial invalid key. Actor probes only read
  state; they cannot invalidate that byte during this call. Bit selection
  returns the same zero/nonzero result without a variable shift loop.
- Each perimeter point contributes a fixed set of direction bits. If all
  its bits are already blocked, the default build skips that point. Once
  all eight direction bits are blocked, it returns immediately. These
  probes have no gameplay side effects. Remaining probes keep their order;
  the final free-direction mask is identical.
- `Occupy` uses the kernel's `SpiRamWriteU16` to write the two identical
  bytes in each row. Column 63 still uses separate byte writes, wrapping
  the second column to zero. The same four bytes are written in row-major
  order, including the original widened y+1 arithmetic.
- The two pure-clearance `PlayerClear(...,0)` callers now test
  `PlayerObstruction` directly. The one touching caller ignores clearance,
  so `PlayerBumpAt` probes once and tail-dispatches to `BumpMonster` or
  `BumpObject`, keeping monster-tag priority. Those C callbacks are marked
  `used` because their callers are now entirely assembly. This removes the
  C wrapper, touch argument and its register save, recovering 30 linked
  bytes relative to the intermediate SPI-only build.

The movement-read and occupancy-transfer changes are conditional on
`!GAUNTLET_TAS_COMPAT`. With TAS compatibility enabled, `MoveMask` and
`Occupy` retain identical assembled instruction bytes to the previous
source (242 and 52 bytes). The wrapper removal applies in both builds
and preserves the same probes, results and interactions.

## Short level 9 benchmark

Two players walking and shooting in the canonical `default/cuzebox.exe`:

| Run | Before | After |
| --- | ---: | ---: |
| Cardinal, 120 updates: missed frames | 10 | 10 |
| Cardinal: average elapsed cycles/update | 127,037.93 | 126,219.67 |
| Cardinal: maximum elapsed cycles | 503,507 | 499,479 |
| Diagonal, 60 updates: missed frames | 7 | 4 |
| Diagonal: average elapsed cycles/update | 135,494.83 | 117,146.22 |
| Diagonal: maximum elapsed cycles | 494,459 | 490,389 |

Average elapsed cycles improve 0.64% and 13.54%, respectively. These
measurements include video/audio interrupts and frame-boundary effects;
the diagonal improvement includes avoiding several missed deadlines.
They are not isolated CPU savings percentages. Long frames remain.

In the fully covered instruction profile for cardinal update 37, byte
reads fall from 87 to 72. Forty single-byte writes become 16 byte writes
and 12 word writes: the same 40 data bytes, with 12 fewer command/address
headers. The update still performs three movement scans and six occupancy
updates.

## Validation and footprint

`tools/check_movement_spi.py` runs 5,312 AVR checks: all 4,096 masked X/Y
origins against the retained production scan, 192 independent occupancy
address/order cases including X wrap and y+1=256, and 1,024 interaction
dispatch cases covering all tag bytes and monster/object priority. The
write mocks preserve the kernel's stronger register-preservation contract.

All 52 serialized fields plus actor/NES/projectile hashes match at every
one of the 180 benchmark updates. Five complete 128 KiB SPI snapshots
match as well. All 114 bundled assets and the UZE firmware CRC verify.
No full TAS replay or hardware timing certification was performed.

Flash is **60,952 / 61,440 bytes**, a net increase of 104 bytes, leaving
**488 free**. Static SRAM remains **3,881 bytes**, with a **215-byte stack
reserve**. `MoveMask` saves two additional registers on the stack (two
bytes); there are no new SRAM arrays or persistent cache state. The
assembly dispatcher removes the prior C wrapper's saved register.

The final UZE SHA-256 is
`faddfbe3ff63f007c8018c2863850f4fec9fa77f5669d0ef054b0a46a7b4513c`.
Reports and prior firmware/source are in `build/movement-spi/`.
Final traces are `build/monster-animation/movement-spi-pruned/` and
`movement-spi-diagonal-pruned/`; other movement-spi traces are intermediate
builds. This remains a local build; uzenet.us is unchanged. No emulator
executables were copied.
