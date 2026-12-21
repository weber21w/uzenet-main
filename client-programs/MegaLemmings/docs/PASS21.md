# Pass 21 - 60-lemming streamed state

## Goal

Raise the engine population ceiling without consuming more of the ATmega644's
scarce static SRAM and without changing the proven Pass-19 video ownership
model.

## SRAM layout

Pass 20 used 24 x 10-byte `LemState` records = 240 bytes. Pass 21 replaces that
array with 60 x 4-byte `LemRender` records = the same 240 bytes. The selector's
96-byte preview continues to alias this pool.

A render record contains the 9-bit world X coordinate, 8-bit Y coordinate,
4-bit state, direction, 2-bit animation frame, and the visual-only status needed
for bomber, pending basher, and open floater drawing. Slot index still determines
the four-color crowd palette and selection marker.

## Full simulation state in SPI RAM

The complete 10-byte records are stored in bank 0 at `0xD000`. The hazard map
occupies `0x7000..0xCFFF`, so the lemming state starts exactly at the first free
byte and uses only 600 bytes through `0xD257`. Compile-time checks reject overlap
or a bank overflow.

Physics does not bulk-copy all 600 bytes into the framebuffer. That tempting
approach is unsafe because a long physics tick can overlap active scanout: the
video mode may need the published SRAM framebuffer while SPI is busy. Instead,
physics remains in `Game_AfterPublish()`, where the new frame is scanned directly
from SRAM and the SPI bus is available. One active `LemState` is read, processed
through a 10-byte local record, written back, and used to refresh its compact
render entry.

## Cross-lemming operations

- Blocker proximity scans `LemRender`, so walkers do not cause N x N SPI reads.
- Cursor hit-testing and Y-centering also use `LemRender`.
- Skill assignment touches only the selected 10-byte SPI record.
- Flinger explosions first range-filter candidates from `LemRender`; only nearby
  candidates are read and rewritten in full.
- Terminal blocker accounting is computed from the compact pool.

The compact pool is updated in physics order, preserving the old same-tick
behavior where an earlier lemming can affect a later one before the later slot is
processed.

## Level conversion

`UL_MAX_LEMS` and both Lix conversion paths now cap at 60 instead of 24. The
existing bundled `MEGALEMM.DAT` is intentionally unchanged; all 25 current curated
levels already use 20 or fewer lemmings. A future pack rebuild can therefore
select compatible source levels with populations from 25 through 60 without
population adaptation.
