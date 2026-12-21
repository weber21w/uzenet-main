# Skip unused restoration reads and reuse object kinds

The default build now skips base-tile/base-palette reads for any row with
no selected restoration tiles. It also reuses the last terrain object's
kind within one player collision check. `ObjectInsert` has moved from C
to assembly, retaining the generic NES cache accessors and both writes.

## Details

`LevelRestorePart` still calls `Stamp` with the same coordinates and mask.
`Stamp` only consumes selected tile entries, so an entirely unselected row
needs no source reads. Masks selecting only one row avoid two SPI transfers;
mask zero avoids all four. Selected reads retain their order, seam splitting
and widened second-row Y arithmetic. TAS builds keep all four original reads.

After its actor pass, `PlayerObstruction` no longer needs the high byte of
candidate Y, and already has a register for object kind. These registers
hold the last interaction-map owner and its kind. Owner zero is invalid
and initializes the cache. Collision checks only read state, so repeated
owner IDs cannot change kind within the call. Different owners replace the
cached value; empty terrain does not invalidate it. Walkover checks and
collision-result priority are unchanged. TAS builds retain the prior reads.

Assembly `ObjectInsert` retains slot and column in r19/r21, which the NES
accessors and their SPI helpers preserve. It performs the same head read,
next-link write, then head write. Using `NesWriteSlow` keeps unchanged-value
suppression and write-through behavior. Its linked section shrinks from
54 to 38 bytes and needs none of the C version's three saved register bytes.
This conversion applies to both default and TAS builds.

## Short level 9 results

Two players walking/shooting in the canonical `default/cuzebox.exe`:

| Run | Before | After |
| --- | ---: | ---: |
| Cardinal, 120 updates: missed frames | 10 | 10 |
| Cardinal: average elapsed cycles/update | 126,219.67 | 126,120.98 |
| Cardinal: maximum elapsed cycles | 499,479 | 498,320 |
| Diagonal, 60 updates: missed frames | 4 | 4 |
| Diagonal: average elapsed cycles/update | 117,146.22 | 117,018.37 |
| Diagonal: maximum elapsed cycles | 490,389 | 489,222 |

This is a small gain: about 99/128 average cycles and 1,159/1,167 cycles
off the longest update. Elapsed measurements include video/audio interrupts
and frame boundaries. Long frames remain.

At profiled cardinal update 37, `ReadWorldRow` calls fall from 28 to 22 and
SPI bulk reads from 58 to 52. Single-byte reads remain 72 in that sample;
the object-kind reuse does not reduce reads in this particular update.

## Validation and size

- `check_restore_part.py --default`: 16,384 AVR cases covering every mask
  byte across X/Y edges, selected read order/data, zero mask, seam X and
  second-row Y=256. Without the option, the existing tool checks TAS order.
- `check_object_insert.py`: 3,072 ordered read/write cases, all byte slot
  values and 12 X edges. C mocks preserve the accessors' r19/r21 contract.
- `check_collision_cull.py`: 15,360 comparisons against retained C rules,
  including repeated and changing terrain owners with distinct kind values.
- Every one of the 52 serialized gameplay fields plus actor/NES/projectile
  hashes matches on all 180 benchmark updates. Five full SPI snapshots match.
- Under TAS compatibility, the assembled `PlayerObstruction` and
  `LevelRestorePart` sections retain their previous instruction bytes
  (552 and 118 bytes). No full TAS replay was run for this pass.
- All 114 bundled assets and the firmware CRC verify.

Flash is **60,966 / 61,440 bytes**, a net increase of 14 bytes, leaving
**474 free**. Static SRAM stays **3,881 bytes**, with a **215-byte stack
reserve**. The caches reuse existing registers and add no SRAM or stack
storage. No raster, actor-limit, gameplay-rule or protocol changes were made.

UZE SHA-256:
`4592f0421f38cf5dbba635e4c03defabb2015e34db0d4e13e145a1e32b404360`.
Reports and prior source/firmware are in `build/restore-reads/`; traces are
`build/monster-animation/restore-reads-after/` and
`restore-reads-diagonal-after/`. No emulator executables were copied.
The uzenet.us publication is unchanged.
